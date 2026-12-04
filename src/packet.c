#include "packet.h"

int BLAST_PacketFromBuffer(unsigned char *buffer, int buffer_size, BLAST_Packet *packet) {
    if (buffer_size > 0) {
        packet->type = buffer[0];
        switch (packet->type) {
            case BLAST_PACKETTYPE_FILE_HDR: {
                unsigned char *ptr = buffer+1;
                SDL_memcpy(&packet->data.file_hdr.file_size, ptr, 8); ptr += 8;
                size_t filename_length = SDL_strlen((char *)ptr);
                packet->data.file_hdr.file_name = SDL_strdup((char *)ptr);
                ptr += filename_length + 1;
                SDL_memcpy(&packet->data.file_hdr.record_size, ptr, 4); ptr += 4;
                SDL_memcpy(&packet->data.file_hdr.max_records_per_packet, ptr, 4); ptr += 4;
                break;
            }
            case BLAST_PACKETTYPE_BLAST: {
                unsigned char *ptr = buffer+1;
                SDL_memcpy(&packet->data.blast.records_size, ptr, 4); ptr += 4;
                packet->data.blast.records = (int *)SDL_malloc(4 * packet->data.blast.records_size);
                SDL_memcpy(packet->data.blast.records, ptr, 4 * packet->data.blast.records_size); ptr += 4 * packet->data.blast.records_size;
                SDL_memcpy(&packet->data.blast.buffer_size, ptr, 4); ptr += 4;
                packet->data.blast.buffer = (unsigned char *)SDL_malloc(packet->data.blast.buffer_size);
                SDL_memcpy(packet->data.blast.buffer, ptr, packet->data.blast.buffer_size);
                break;
            }
            case BLAST_PACKETTYPE_IS_BLAST_OVER: {
                unsigned char *ptr = buffer+1;
                SDL_memcpy(&packet->data.is_blast_over.records_count, ptr, 4); ptr += 4;
                break;
            }
            case BLAST_PACKETTYPE_REC_MISS: {
                unsigned char *ptr = buffer+1;
                SDL_memcpy(&packet->data.rec_miss.records_size, ptr, 4); ptr += 4;
                if (packet->data.rec_miss.records_size > 0) {
                    packet->data.rec_miss.records_lower = SDL_malloc(4*packet->data.rec_miss.records_size);
                    SDL_memcpy(packet->data.rec_miss.records_lower, ptr, 4*packet->data.rec_miss.records_size); ptr += 4*packet->data.rec_miss.records_size;
                    packet->data.rec_miss.records_upper = SDL_malloc(4*packet->data.rec_miss.records_size);
                    SDL_memcpy(packet->data.rec_miss.records_upper, ptr, 4*packet->data.rec_miss.records_size);
                } else {
                    packet->data.rec_miss.records_lower = NULL;
                    packet->data.rec_miss.records_upper = NULL;
                }
                break;
            }
            default: {
                break;
            }
        }
    } else {
        packet->type = BLAST_PACKETTYPE_ERROR;
    }
    return 0;
}

int BLAST_PacketToBuffer(BLAST_Packet *packet, unsigned char *buffer, int buffer_size) {
    buffer[0] = packet->type;
    switch (packet->type) {
        case BLAST_PACKETTYPE_FILE_HDR: {
            unsigned char *ptr = buffer+1;
            SDL_memcpy(ptr, &packet->data.file_hdr.file_size, 8); ptr += 8;
            for (int i = 0; i <= SDL_strlen(packet->data.file_hdr.file_name); ++i) {
                ptr[0] = packet->data.file_hdr.file_name[i];
                ++ptr;
            }
            SDL_memcpy(ptr, &packet->data.file_hdr.record_size, 4); ptr += 4;
            SDL_memcpy(ptr, &packet->data.file_hdr.max_records_per_packet, 4); ptr += 4;
            return ptr-buffer;
        }
        case BLAST_PACKETTYPE_BLAST: {
            unsigned char *ptr = buffer+1;
            SDL_memcpy(ptr, &packet->data.blast.records_size, 4); ptr += 4;
            SDL_memcpy(ptr, packet->data.blast.records, 4*packet->data.blast.records_size); ptr += 4*packet->data.blast.records_size;
            SDL_memcpy(ptr, &packet->data.blast.buffer_size, 4); ptr += 4;
            SDL_memcpy(ptr, packet->data.blast.buffer, packet->data.blast.buffer_size); ptr += packet->data.blast.buffer_size;
            return ptr-buffer;
        }
        case BLAST_PACKETTYPE_IS_BLAST_OVER: {
            unsigned char *ptr = buffer+1;
            SDL_memcpy(ptr, &packet->data.is_blast_over.records_count, 4); ptr += 4;
            return ptr-buffer;
        }
        case BLAST_PACKETTYPE_REC_MISS: {
            unsigned char *ptr = buffer+1;
            SDL_memcpy(ptr, &packet->data.rec_miss.records_size, 4); ptr += 4;
            if (packet->data.rec_miss.records_size > 0) {
                SDL_memcpy(ptr, packet->data.rec_miss.records_lower, 4*packet->data.rec_miss.records_size); ptr += 4*packet->data.rec_miss.records_size;
                SDL_memcpy(ptr, packet->data.rec_miss.records_upper, 4*packet->data.rec_miss.records_size); ptr += 4*packet->data.rec_miss.records_size;
            }
            return ptr-buffer;
        }
        default: {
            return 1;
        }
    }
}