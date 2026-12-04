#ifndef RECEIVER_H
#define RECEIVER_H

#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>

#include "packet.h"

typedef enum BLAST_ReceiverState : Uint8 {
    BLAST_RECEIVERSTATE_INIT,
    BLAST_RECEIVERSTATE_RECEIVED_FILE_HDR,
    BLAST_RECEIVERSTATE_SENT_FILE_HDR_ACK,
    BLAST_RECEIVERSTATE_PROCESS_BLAST,
    BLAST_RECEIVERSTATE_RECEIVED_BLAST,
    BLAST_RECEIVERSTATE_RECEIVED_IS_BLAST_OVER,
    BLAST_RECEIVERSTATE_SENT_REC_MISS,
    BLAST_RECEIVERSTATE_RECEIVED_DISCONNECT
} BLAST_ReceiverState;

typedef struct BLAST_Receiver {
    unsigned int uuid; // This UUID isn't used for anything except logging.
    int packet_loss;

    unsigned short port;

    SDL_Thread *thread;
    
    NET_Address *sender_address;
    Uint16 sender_port;
    
    BLAST_ReceiverState state;

    unsigned long long file_size;
    char *file_name;

    unsigned long long record_size;

    int records_count;
    unsigned char *records_written;
    int records_written_count;
    int records_lost_count;
} BLAST_Receiver;

typedef struct BLAST_Receiver_WriteData {
    int record;
    void *buffer;
} BLAST_Receiver_WriteData;

BLAST_Receiver *BLAST_CreateReceiver(unsigned short port, int packet_loss);
int BLAST_RunReceiver(void *receiver);

#endif