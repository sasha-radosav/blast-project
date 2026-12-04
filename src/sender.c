#include "packet.h"
#include <SDL3/SDL_asyncio.h>
#include <SDL3_net/SDL_net.h>
#include "sender.h"

BLAST_Sender *BLAST_CreateSender(unsigned short port, NET_Address *receiver_address, unsigned short receiver_port, char *file_path, char *file_name, int record_size, int max_records_per_packet, int packet_loss) {
    BLAST_Sender *sender = SDL_malloc(sizeof(BLAST_Sender));

    sender->uuid = SDL_rand_bits();
    sender->packet_loss = packet_loss;

    sender->port = port;
    sender->receiver_address = NET_RefAddress(receiver_address);
    sender->receiver_port = receiver_port;
    sender->file_path = SDL_strdup(file_path);

    sender->file_name = SDL_strdup(file_name);
    sender->record_size = record_size;
    sender->max_records_per_packet = max_records_per_packet;

    sender->state = BLAST_SENDERSTATE_INIT;

    // Default values for other stuff that'll be set later.
    sender->file_size = 0;
    sender->records_count = 0;
    sender->records_sent = NULL;
    sender->records_sent_count = 0;
    sender->records_lost_count = 0;

    sender->thread = SDL_CreateThread(BLAST_RunSender, NULL, sender);

    return sender;
}

int BLAST_RunSender(void *sender) {
    BLAST_Sender *_sender = sender;

    // SDL_Log("[Sender %.8X]: Start thread.\n", _sender->uuid);
    
    // SDL_Log("[Sender %.8X]: Create socket.\n", _sender->uuid);
    NET_DatagramSocket *socket = NET_CreateDatagramSocket(NULL, _sender->port, 0);
    if (socket == NULL) {
        // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
        return -1;
    }
    void *sockets[1] = {socket};
    // SDL_Log("[Sender %.8X]: Socket created.\n", _sender->uuid);

    NET_SimulateDatagramPacketLoss(socket, _sender->packet_loss);

    NET_Datagram *datagram;
    BLAST_Packet packet;
    int buffer_size = 0;
    unsigned char buffer[65536], buffer2[65536];

    SDL_AsyncIO *io = SDL_AsyncIOFromFile(_sender->file_path, "r");
    if (io == NULL) {
        // SDL_Log("[Sender %.8X]: Could not open file \"%s\".\n", _sender->uuid, _sender->file_path);
        NET_DestroyDatagramSocket(socket);
        return -1;
    }
    SDL_AsyncIOQueue *io_queue = SDL_CreateAsyncIOQueue();
    int io_queue_size = 0;

    _sender->file_size = SDL_GetAsyncIOSize(io);
    _sender->records_count = (_sender->file_size + _sender->record_size - 1) / _sender->record_size;
    _sender->records_sent = (unsigned char *)SDL_malloc(_sender->records_count);
    for (int i = 0; i < _sender->records_count; ++i) { _sender->records_sent[i] = 0; }
    _sender->records_sent_count = 0;

    bool loop = true;
    while (loop) {
        switch (_sender->state) {
            case BLAST_SENDERSTATE_INIT: {
                // Send FILE_HDR.
                // SDL_Log("[Sender %.8X]: Send FILE_HDR.\n", _sender->uuid);
                packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_FILE_HDR, .data={.file_hdr={
                    .file_size=_sender->file_size,
                    .file_name=_sender->file_name,
                    .record_size=_sender->record_size,
                    .max_records_per_packet=_sender->max_records_per_packet
                }}};
                buffer_size = BLAST_PacketToBuffer(&packet, buffer, 65536);
                // SDL_Log("[Sender %.8X]: Buffer size: %d.\n", _sender->uuid, buffer_size);
                if (NET_SendDatagram(socket, _sender->receiver_address, _sender->receiver_port, buffer, buffer_size)) {
                    // SDL_Log("[Sender %.8X]: Sent FILE_HDR.\n", _sender->uuid);
                } else {
                    // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                _sender->state = BLAST_SENDERSTATE_SENT_FILE_HDR;
                break;
            }
            case BLAST_SENDERSTATE_SENT_FILE_HDR: {
                // Wait for FILE_HDR_ACK or timeout after 0.1s.
                // SDL_Log("[Sender %.8X]: Wait for FILE_HDR_ACK or timeout after 0.1s.\n", _sender->uuid);
                int wait = NET_WaitUntilInputAvailable(sockets, 1, 1*100);
                if (wait > 0) {
                    while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                        if (NET_CompareAddresses(datagram->addr, _sender->receiver_address) != 0 || datagram->port != _sender->receiver_port) {
                            continue;
                        }
                        BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                        if (packet.type == BLAST_PACKETTYPE_FILE_HDR_ACK) {
                            _sender->state = BLAST_SENDERSTATE_RECEIVED_FILE_HDR_ACK;
                        }
                        NET_DestroyDatagram(datagram);
                    }
                } else if (wait == 0) {
                    // Resend FILE_HDR.
                    // SDL_Log("[Sender %.8X]: Timed out.\n", _sender->uuid);
                    _sender->state = BLAST_SENDERSTATE_INIT;
                } else {
                    // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                break;
            }
            case BLAST_SENDERSTATE_RECEIVED_FILE_HDR_ACK: {
                // Send BLASTs until all records sent.
                // SDL_Log("[Sender %.8X]: Send BLASTs until all records sent.\n", _sender->uuid);
                while (_sender->records_sent_count < _sender->records_count) {
                    // Queue up to MAX_RECORDS_PER_PACKET reads.
                    // SDL_Log("[Sender %.8X]: Queue up to %d reads.\n", _sender->uuid, _sender->max_records_per_packet);
                    int records_selected_count = 0;
                    int *records_selected = (int *)SDL_malloc(4*_sender->max_records_per_packet);
                    int _buffer_size = 0;
                    for (int i = 0; i < _sender->records_count && records_selected_count < _sender->max_records_per_packet; ++i) {
                        if (_sender->records_sent[i] == 0) {
                            int size = _sender->record_size;
                            if (i == _sender->records_count - 1 && _sender->file_size % _sender->record_size != 0) {
                                size = _sender->file_size % _sender->record_size;
                            }
                            _buffer_size += size;
                            SDL_ReadAsyncIO(io,
                                buffer + _sender->record_size * records_selected_count,
                                _sender->record_size * i,
                                size,
                                io_queue,
                                (void *)(long long)i);
                            _sender->records_sent[i] = 1;
                            ++_sender->records_sent_count;
                            records_selected[records_selected_count] = i;
                            ++records_selected_count;
                        }
                    }
                    // Wait for queued reads to finish.
                    // SDL_Log("[Sender %.8X]: Queued %d reads.\n", _sender->uuid, records_selected_count);
                    io_queue_size = records_selected_count;
                    SDL_AsyncIOOutcome outcome;
                    while (io_queue_size > 0) {
                        if (SDL_WaitAsyncIOResult(io_queue, &outcome, -1)) {
                            io_queue_size -= 1;
                        }
                    }
                    // Send BLAST.
                    // SDL_Log("[Sender %.8X]: Send BLAST.\n", _sender->uuid);
                    packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_BLAST, .data={.blast={
                        .records_size=records_selected_count,
                        .records=records_selected,
                        .buffer_size=_buffer_size,
                        .buffer=buffer
                    }}};
                    buffer_size = BLAST_PacketToBuffer(&packet, buffer2, 65536);
                    // SDL_Log("[Sender %.8X]: Buffer size: %d.\n", _sender->uuid, buffer_size);
                    if (NET_SendDatagram(socket, _sender->receiver_address, _sender->receiver_port, buffer2, buffer_size)) {
                        // SDL_Log("[Sender %.8X]: Sent BLAST.\n", _sender->uuid);
                    } else {
                        // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                        SDL_Delay(10*1000);
                        loop = false;
                    }
                }
                _sender->state = BLAST_SENDERSTATE_SENT_BLASTS;
                break;
            }
            case BLAST_SENDERSTATE_SENT_BLASTS: {
                // Send IS_BLAST_OVER.
                // SDL_Log("[Sender %.8X]: Send IS_BLAST_OVER.\n", _sender->uuid);
                packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_IS_BLAST_OVER, .data={.is_blast_over={
                    .records_count=_sender->records_count
                }}};
                buffer_size = BLAST_PacketToBuffer(&packet, buffer, 65536);
                // SDL_Log("[Sender %.8X]: Buffer size: %d.\n", _sender->uuid, buffer_size);
                if (NET_SendDatagram(socket, _sender->receiver_address, _sender->receiver_port, buffer, buffer_size)) {
                    // SDL_Log("[Sender %.8X]: Sent IS_BLAST_OVER.\n", _sender->uuid);
                } else {
                    // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                _sender->state = BLAST_SENDERSTATE_SENT_IS_BLAST_OVER;
                break;
            }
            case BLAST_SENDERSTATE_SENT_IS_BLAST_OVER: {
                // Wait for REC_MISS or timeout after 0.1s.
                // SDL_Log("[Sender %.8X]: Wait for REC_MISS or timeout after 0.1s.\n", _sender->uuid);
                int wait = NET_WaitUntilInputAvailable(sockets, 1, 1*100);
                if (wait > 0) {
                    while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                        if (NET_CompareAddresses(datagram->addr, _sender->receiver_address) != 0 || datagram->port != _sender->receiver_port) {
                            continue;
                        }
                        BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                        if (packet.type == BLAST_PACKETTYPE_REC_MISS) {
                            for (int i = 0; i < packet.data.rec_miss.records_size; ++i) {
                                for (int j = packet.data.rec_miss.records_lower[i]; j <= packet.data.rec_miss.records_upper[i]; ++j) {
                                    _sender->records_sent[j] = 0;
                                    _sender->records_sent_count -= 1;
                                    _sender->records_lost_count += 1;
                                }
                            }
                            _sender->state = BLAST_SENDERSTATE_RECEIVED_REC_MISS;
                        }
                        NET_DestroyDatagram(datagram);
                    }
                } else if (wait == 0) {
                    // Resend IS_BLAST_OVER.
                    // SDL_Log("[Sender %.8X]: Timed out.\n", _sender->uuid);
                    _sender->state = BLAST_SENDERSTATE_SENT_BLASTS;
                } else {
                    // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                break;
            }
            case BLAST_SENDERSTATE_RECEIVED_REC_MISS: {
                // If REC_MISS is empty, send disconnect. Otherwise, send remaining BLASTs.
                if (packet.data.rec_miss.records_size == 0) {
                    // SDL_Log("[Sender %.8X]: REC_MISS is empty. Send DISCONNECT and quit.\n", _sender->uuid);
                    packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_DISCONNECT, .data={.disconnect={
                        // Nothing here.
                    }}};
                    buffer_size = BLAST_PacketToBuffer(&packet, buffer, 65536);
                    // SDL_Log("[Sender %.8X]: Buffer size: %d.\n", _sender->uuid, buffer_size);
                    if (NET_SendDatagram(socket, _sender->receiver_address, _sender->receiver_port, buffer, buffer_size)) {
                        // SDL_Log("[Sender %.8X]: Sent DISCONNECT.\n", _sender->uuid);
                    } else {
                        // SDL_Log("[Sender %.8X]: ERROR: %s", _sender->uuid, SDL_GetError());
                        SDL_Delay(10*1000);
                        loop = false;
                    }
                    _sender->state = BLAST_SENDERSTATE_SENT_DISCONNECT;
                } else {
                    // SDL_Log("[Sender %.8X]: REC_MISS is not empty. Resend requested BLASTs.\n", _sender->uuid);
                    _sender->state = BLAST_SENDERSTATE_RECEIVED_FILE_HDR_ACK;
                }
                break;
            }
            case BLAST_SENDERSTATE_SENT_DISCONNECT: {
                loop = false;
                break;
            }
        }
    }

    // SDL_Log("[Sender %.8X]: Free memory.\n", _sender->uuid);

    SDL_CloseAsyncIO(io, true, io_queue, NULL);
    SDL_DestroyAsyncIOQueue(io_queue);

    NET_DestroyDatagramSocket(socket);

    // SDL_Log("[Sender %.8X]: Quit thread.\n", _sender->uuid);

    return 0;
}