#ifndef SENDER_H
#define SENDER_H

#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>

typedef enum BLAST_SenderState : Uint8 {
    BLAST_SENDERSTATE_INIT,
    BLAST_SENDERSTATE_SENT_FILE_HDR,
    BLAST_SENDERSTATE_RECEIVED_FILE_HDR_ACK,
    BLAST_SENDERSTATE_SENT_BLASTS,
    BLAST_SENDERSTATE_SENT_IS_BLAST_OVER,
    BLAST_SENDERSTATE_RECEIVED_REC_MISS,
    BLAST_SENDERSTATE_SENT_DISCONNECT
} BLAST_SenderState;

typedef struct BLAST_Sender {
    unsigned int uuid; // This UUID isn't used for anything except logging.
    int packet_loss;

    unsigned short port;
    NET_Address *receiver_address;
    unsigned short receiver_port;
    char *file_path;
    
    SDL_Thread *thread;
    
    BLAST_SenderState state;

    char *file_name;
    int record_size;
    int max_records_per_packet;

    unsigned long long file_size;
    int records_count;
    unsigned char *records_sent;
    int records_sent_count;
    int records_lost_count;
} BLAST_Sender;

BLAST_Sender *BLAST_CreateSender(unsigned short port, NET_Address *receiver_address, unsigned short receiver_port, char *file_path, char *file_name, int record_size, int max_records_per_packet, int packet_loss);
int BLAST_RunSender(void *sender);

#endif