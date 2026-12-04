#ifndef PACKET_H
#define PACKET_H

#include <SDL3/SDL.h>

typedef enum BLAST_PacketType : Uint8 {
    BLAST_PACKETTYPE_FILE_HDR,
    BLAST_PACKETTYPE_FILE_HDR_ACK,
    BLAST_PACKETTYPE_BLAST,
    BLAST_PACKETTYPE_IS_BLAST_OVER,
    BLAST_PACKETTYPE_REC_MISS,
    BLAST_PACKETTYPE_DISCONNECT,
    BLAST_PACKETTYPE_ERROR = 0xFF
} BLAST_PacketType;

typedef union BLAST_PacketData {
    struct {
        unsigned long long file_size;
        char *file_name;
        int record_size;
        int max_records_per_packet;
    } file_hdr;
    struct {
        // Nothing here. In case we need to add something later.
    } file_hdr_ack;
    struct {
        int records_size;
        int *records;
        int buffer_size;
        unsigned char *buffer;
    } blast;
    struct {
        int records_count;
    } is_blast_over;
    struct {
        int records_size;
        int *records_lower;
        int *records_upper;
    } rec_miss;
    struct {
        // Nothing here. In case we need to add something later.
    } disconnect;
} BLAST_PacketData;

typedef struct BLAST_Packet {
    BLAST_PacketType type;
    BLAST_PacketData data;
} BLAST_Packet;

int BLAST_PacketFromBuffer(unsigned char *buffer, int buffer_size, BLAST_Packet *packet);
int BLAST_PacketToBuffer(BLAST_Packet *packet, unsigned char *buffer, int buffer_size);

#endif