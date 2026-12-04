#include "packet.h"
#include <SDL3/SDL_asyncio.h>
#include <SDL3_net/SDL_net.h>
#include "receiver.h"

BLAST_Receiver *BLAST_CreateReceiver(unsigned short port, int packet_loss) {
    BLAST_Receiver *receiver = SDL_malloc(sizeof(BLAST_Receiver));

    receiver->uuid = SDL_rand_bits();
    receiver->packet_loss = packet_loss;

    receiver->port = port;

    receiver->state = BLAST_RECEIVERSTATE_INIT;

    // Default values for other stuff that'll be set later.
    receiver->file_size = 0;
    receiver->records_count = 0;
    receiver->records_written = NULL;
    receiver->records_written_count = 0;

    receiver->thread = SDL_CreateThread(BLAST_RunReceiver, NULL, receiver);
    SDL_DetachThread(receiver->thread);
    
    return receiver;
}

int process_blast(BLAST_Receiver *_receiver, BLAST_Packet packet, SDL_AsyncIO *io, SDL_AsyncIOQueue *io_queue, int *io_queue_size) {
    // Attempt to start async write operations, don't necessarily wait for them to finish.
    // SDL_Log("[Receiver %.8X]: Process BLAST.\n", _receiver->uuid);
    for (int i = 0; i < packet.data.blast.records_size; ++i) {
        unsigned long long size = _receiver->record_size;
        if (packet.data.blast.records[i] == _receiver->records_count - 1) {
            size = _receiver->file_size - (unsigned long long)packet.data.blast.records[i] * _receiver->record_size;
        }

        unsigned char *tmp_buffer = SDL_malloc(size);
        // SDL_Log("[Receiver %.8X]: packet.data.blast.buffer: \"%s\".", _receiver->uuid, packet.data.blast.buffer);
        SDL_memcpy(tmp_buffer, packet.data.blast.buffer + _receiver->record_size * i, size);

        BLAST_Receiver_WriteData *write_data = SDL_malloc(sizeof(BLAST_Receiver_WriteData));
        write_data->record = packet.data.blast.records[i];
        write_data->buffer = tmp_buffer;

        bool queued = SDL_WriteAsyncIO(io,
            tmp_buffer,
            _receiver->record_size * packet.data.blast.records[i],
            size,
            io_queue,
            write_data);
                    
        if (queued) {
            *io_queue_size = *io_queue_size + 1;
        } else {
            // SDL_Log("[Receiver %.8X]: ERROR: %s\n", _receiver->uuid, SDL_GetError());
        }
    }
    // SDL_Log("[Receiver %.8X]: Queued %d writes.\n", _receiver->uuid, packet.data.blast.records_size);
    return 0;
}

int BLAST_RunReceiver(void *receiver) {
    BLAST_Receiver *_receiver = receiver;

    // SDL_Log("[Receiver %.8X]: Start thread.\n", _receiver->uuid);
    
    // SDL_Log("[Receiver %.8X]: Create socket.\n", _receiver->uuid);
    NET_DatagramSocket *socket = NET_CreateDatagramSocket(NULL, _receiver->port, 0);
    if (socket == NULL) {
        // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
        return -1;
    }
    void *sockets[1] = {socket};
    // SDL_Log("[Receiver %.8X]: Socket created.\n", _receiver->uuid);

    NET_SimulateDatagramPacketLoss(socket, _receiver->packet_loss);

    NET_Datagram *datagram;
    BLAST_Packet packet;
    int buffer_size = 0;
    unsigned char buffer[65536], buffer2[65536];

    SDL_AsyncIO *io;
    SDL_AsyncIOQueue *io_queue;
    int io_queue_size = 0;

    bool loop = true;
    while (loop) {
        switch (_receiver->state) {
            case BLAST_RECEIVERSTATE_INIT: {
                // Wait for FILE_HDR or timeout after 1h.
                // SDL_Log("[Receiver %.8X]: Wait for FILE_HDR or timeout after 1h.\n", _receiver->uuid);
                int wait = NET_WaitUntilInputAvailable(sockets, 1, 60*60*1000);
                if (wait > 0) {
                    while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                        BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                        if (packet.type == BLAST_PACKETTYPE_FILE_HDR) {
                            _receiver->sender_address = NET_RefAddress(datagram->addr);
                            _receiver->sender_port = datagram->port;

                            _receiver->file_size = packet.data.file_hdr.file_size;
                            _receiver->file_name = packet.data.file_hdr.file_name;

                            _receiver->record_size = packet.data.file_hdr.record_size;

                            // SDL_Log("[Receiver %.8X]: Creating ASYNC IO for file \"%s\".\n", _receiver->uuid, packet.data.file_hdr.file_name);

                            io = SDL_AsyncIOFromFile(_receiver->file_name, "w");
                            if (io == NULL) {
                                // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                                SDL_Delay(10*1000);
                                loop = false;
                            }
                            io_queue = SDL_CreateAsyncIOQueue();
                            if (io_queue == NULL) {
                                // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                                SDL_Delay(10*1000);
                                loop = false;
                            }

                            _receiver->records_count = (_receiver->file_size + _receiver->record_size - 1) / _receiver->record_size;
                            _receiver->records_written = (unsigned char *)SDL_malloc(_receiver->records_count);
                            for (int i = 0; i < _receiver->records_count; ++i) { _receiver->records_written[i] = 0; }
                            _receiver->records_written_count = 0;

                            _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_FILE_HDR;
                        }
                        NET_DestroyDatagram(datagram);
                    }
                } else if (wait == 0) {
                    loop = false;
                } else {
                    // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                break;
            }
            case BLAST_RECEIVERSTATE_RECEIVED_FILE_HDR: {
                // Send FILE_HDR_ACK.
                // SDL_Log("[Receiver %.8X]: Send FILE_HDR_ACK.\n", _receiver->uuid);
                packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_FILE_HDR_ACK, .data={.file_hdr_ack={
                    // Nothing here.
                }}};
                buffer_size = BLAST_PacketToBuffer(&packet, buffer, 65536);
                // SDL_Log("[Receiver %.8X]: Buffer size: %d.\n", _receiver->uuid, buffer_size);
                if (NET_SendDatagram(socket, _receiver->sender_address, _receiver->sender_port, buffer, buffer_size)) {
                    // SDL_Log("[Receiver %.8X]: Sent FILE_HDR_ACK.\n", _receiver->uuid);
                } else {
                    // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                _receiver->state = BLAST_RECEIVERSTATE_SENT_FILE_HDR_ACK;
                break;
            }
            case BLAST_RECEIVERSTATE_SENT_FILE_HDR_ACK: {
                // Wait for BLAST or timeout after 0.1s.
                // SDL_Log("[Receiver %.8X]: Wait for BLAST or timeout after 0.1s.\n", _receiver->uuid);
                int wait = NET_WaitUntilInputAvailable(sockets, 1, 1*100);
                if (wait > 0) {
                    while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                        if (NET_CompareAddresses(datagram->addr, _receiver->sender_address) != 0 || datagram->port != _receiver->sender_port) {
                            continue;
                        }
                        BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                        if (packet.type == BLAST_PACKETTYPE_BLAST) {
                            process_blast(_receiver, packet, io, io_queue, &io_queue_size);
                            _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_BLAST;
                        }
                        NET_DestroyDatagram(datagram);
                    }
                } else if (wait == 0) {
                    // Resend FILE_HDR_ACK.
                    // SDL_Log("[Receiver %.8X]: Timed out.\n", _receiver->uuid);
                    _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_FILE_HDR;
                } else {
                    // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                break;
            }
            case BLAST_RECEIVERSTATE_PROCESS_BLAST: {
                // Moved to process_blast();
                _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_BLAST;
                break;
            }
            case BLAST_RECEIVERSTATE_RECEIVED_BLAST: {
                // Wait indefinitely for more BLASTs or IS_BLAST_OVER.
                // SDL_Log("[Receiver %.8X]: Wait for BLAST or IS_BLAST_OVER.\n", _receiver->uuid);
                int wait = NET_WaitUntilInputAvailable(sockets, 1, -1);
                if (wait > 0) {
                    while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                        if (NET_CompareAddresses(datagram->addr, _receiver->sender_address) != 0 || datagram->port != _receiver->sender_port) {
                            continue;
                        }
                        BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                        if (packet.type == BLAST_PACKETTYPE_BLAST) {
                            process_blast(_receiver, packet, io, io_queue, &io_queue_size);
                        }
                        if (packet.type == BLAST_PACKETTYPE_IS_BLAST_OVER) {
                            _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_IS_BLAST_OVER;
                        }
                        NET_DestroyDatagram(datagram);
                    }
                } else {
                    // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                break;
            }
            case BLAST_RECEIVERSTATE_RECEIVED_IS_BLAST_OVER: {
                // Wait for pending async writes to finish.
                // SDL_Log("[Receiver %.8X]: Wait for queued writes to finish.\n", _receiver->uuid);
                SDL_AsyncIOOutcome outcome;
                while (io_queue_size > 0) {
                    bool wait = SDL_WaitAsyncIOResult(io_queue, &outcome, -1);
                    if (wait) {
                        --io_queue_size;
                        BLAST_Receiver_WriteData *write_data = outcome.userdata;
                        if (outcome.result == SDL_ASYNCIO_COMPLETE) {
                            if (_receiver->records_written[write_data->record] == 0) {
                                _receiver->records_written[write_data->record] = 1;
                                _receiver->records_written_count += 1;
                            }
                        }
                        SDL_free(write_data->buffer);
                        SDL_free(write_data);
                    }
                }
                // Prepare list of missed records.
                // SDL_Log("[Receiver %.8X]: Prepare list of missed records.\n", _receiver->uuid);
                int *records_missed_lower = NULL;
                int *records_missed_upper = NULL;
                int record_index = 0;
                if (_receiver->records_count != _receiver->records_written_count) {
                    records_missed_lower = SDL_malloc(4*_receiver->records_count);
                    records_missed_upper = SDL_malloc(4*_receiver->records_count);
                    record_index = 0;
                    for (int i = 0; i < _receiver->records_count; ++i) {
                        if (_receiver->records_written[i] == 0) {
                            int j = i + 1;
                            while (_receiver->records_written[j] == 0 && j < _receiver->records_count) { ++j; }
                            records_missed_lower[record_index] = i;
                            records_missed_upper[record_index] = j-1;
                            // SDL_Log("[Receiver %.8X]: (%d, %d)\n", _receiver->uuid, i, j-1);
                            ++record_index;
                            i = j;
                        }
                    }
                }
                // SDL_Log("[Receiver %.8X]: record_index: %d.\n", _receiver->uuid, record_index);
                // Send REC_MISS.
                // SDL_Log("[Receiver %.8X]: Send REC_MISS.\n", _receiver->uuid);
                packet = (BLAST_Packet){.type=BLAST_PACKETTYPE_REC_MISS, .data={.rec_miss={
                    .records_size=record_index,
                    .records_lower=records_missed_lower,
                    .records_upper=records_missed_upper
                }}};
                buffer_size = BLAST_PacketToBuffer(&packet, buffer, 65536);
                // SDL_Log("[Receiver %.8X]: Buffer size: %d.\n", _receiver->uuid, buffer_size);
                if (NET_SendDatagram(socket, _receiver->sender_address, _receiver->sender_port, buffer, buffer_size)) {
                    // SDL_Log("[Receiver %.8X]: Sent REC_MISS.\n", _receiver->uuid);
                } else {
                    // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                    SDL_Delay(10*1000);
                    loop = false;
                }
                _receiver->state = BLAST_RECEIVERSTATE_SENT_REC_MISS;
                break;
            }
            case BLAST_RECEIVERSTATE_SENT_REC_MISS: {
                bool done = (_receiver->records_written_count == _receiver->records_count);
                if (done) {
                    // Wait for DISCONNECT or disconnect anyway after 10s.
                    // SDL_Log("[Receiver %.8X]: Wait for DISCONNECT or timeout after 10s.\n", _receiver->uuid);
                    int wait = NET_WaitUntilInputAvailable(sockets, 1, 10*1000);
                    if (wait > 0) {
                        while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                            if (NET_CompareAddresses(datagram->addr, _receiver->sender_address) != 0 || datagram->port != _receiver->sender_port) {
                                continue;
                            }
                            BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                            if (packet.type == BLAST_PACKETTYPE_IS_BLAST_OVER) {
                                BLAST_Packet packet2 = (BLAST_Packet){.type=BLAST_PACKETTYPE_REC_MISS, .data={.rec_miss={
                                    .records_size=0,
                                    .records_lower=NULL,
                                    .records_upper=NULL
                                }}};
                                buffer_size = BLAST_PacketToBuffer(&packet2, buffer, sizeof(buffer));
                                NET_SendDatagram(socket, _receiver->sender_address, _receiver->sender_port, buffer, buffer_size);
                            }
                            if (packet.type == BLAST_PACKETTYPE_DISCONNECT) {
                                _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_DISCONNECT;
                            }
                            NET_DestroyDatagram(datagram);
                        }
                    } else if (wait == 0) {
                        // Disconnect anyway.
                        // SDL_Log("[Receiver %.8X]: Timed out.\n", _receiver->uuid);
                        _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_DISCONNECT;
                    } else {
                        // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                        SDL_Delay(10*1000);
                        loop = false;
                    }
                } else {
                    // Wait for BLAST or timeout after 0.1s.
                    // SDL_Log("[Receiver %.8X]: Wait for BLAST or timeout after 0.1s.\n", _receiver->uuid);
                    int wait = NET_WaitUntilInputAvailable(sockets, 1, 1*100);
                    if (wait > 0) {
                        while (NET_ReceiveDatagram(socket, &datagram) && datagram != NULL) {
                            if (NET_CompareAddresses(datagram->addr, _receiver->sender_address) != 0 || datagram->port != _receiver->sender_port) {
                                continue;
                            }
                            BLAST_PacketFromBuffer(datagram->buf, datagram->buflen, &packet);
                            if (packet.type == BLAST_PACKETTYPE_BLAST) {
                                process_blast(_receiver, packet, io, io_queue, &io_queue_size);
                                _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_BLAST;
                            }
                            NET_DestroyDatagram(datagram);
                        }
                    } else if (wait == 0) {
                        // Resend IS_BLAST_OVER.
                        // SDL_Log("[Receiver %.8X]: Timed out.\n", _receiver->uuid);
                        _receiver->state = BLAST_RECEIVERSTATE_RECEIVED_IS_BLAST_OVER;
                    } else {
                        // SDL_Log("[Receiver %.8X]: ERROR: %s", _receiver->uuid, SDL_GetError());
                        SDL_Delay(10*1000);
                        loop = false;
                    }
                }
                break;
            }
            case BLAST_RECEIVERSTATE_RECEIVED_DISCONNECT: {
                // SDL_Log("[Receiver %.8X]: Free memory.\n", _receiver->uuid);
                SDL_free(_receiver->records_written);
                SDL_CloseAsyncIO(io, true, io_queue, NULL);
                SDL_DestroyAsyncIOQueue(io_queue);
                loop = false;
                break;
            }
        }
    }

    // SDL_Log("[Receiver %.8X]: Free memory.\n", _receiver->uuid);

    NET_DestroyDatagramSocket(socket);

    // SDL_Log("[Receiver %.8X]: Quit thread.\n", _receiver->uuid);

    return 0;
}