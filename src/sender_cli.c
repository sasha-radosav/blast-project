#include "sender.h"
#include <stdio.h>
#include <SDL3_net/SDL_net.h>

int main(int argc, char **argv) {
    unsigned short port = 0;
    NET_Address *receiver_address = NULL;
    unsigned short receiver_port = 0;
    char *file_path = NULL;
    char *file_name = NULL;
    int record_size = 1024;
    int max_records_per_packet = 16;
    int packet_loss = 0;

    NET_Init();

    for (int i = 1; i + 1 < argc; i += 2) {
        if (SDL_strcmp(argv[i], "--port") == 0 || SDL_strcmp(argv[i], "-p") == 0) {
            port = atoi(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--receiveraddress") == 0 || SDL_strcmp(argv[i], "-ra") == 0) {
            receiver_address = NET_RefAddress(NET_ResolveHostname(argv[i+1]));
        }
        if (SDL_strcmp(argv[i], "--receiverport") == 0 || SDL_strcmp(argv[i], "-rp") == 0) {
            receiver_port = atoi(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--filepath") == 0 || SDL_strcmp(argv[i], "-fp") == 0) {
            file_path = SDL_strdup(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--filename") == 0 || SDL_strcmp(argv[i], "-fn") == 0) {
            file_name = SDL_strdup(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--recordsize") == 0 || SDL_strcmp(argv[i], "-rs") == 0) {
            record_size = atoi(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--maxrecords") == 0 || SDL_strcmp(argv[i], "-mr") == 0) {
            max_records_per_packet = atoi(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--packetloss") == 0 || SDL_strcmp(argv[i], "-pl") == 0) {
            packet_loss = atoi(argv[i+1]);
        }
    }

    if (port == 0) {
        SDL_Log("Must specify port to send from with --port (-p).\n");
        return -1;
    }
    if (receiver_address == NULL) {
        SDL_Log("Must specify receiver's address with --receiveraddress (-ra).\n");
        return -1;
    }
    if (receiver_port == 0) {
        SDL_Log("Must specify receiver's port with --receiverport (-rp).\n");
        return -1;
    }
    if (file_path == NULL) {
        SDL_Log("Must specify path of file to send with --filepath (-fp).\n");
        return -1;
    }
    if (file_name == NULL) {
        char *s1 = SDL_strrchr(file_path, '/');
        char *s2 = SDL_strrchr(file_path, '\\');
        file_name = (s1 >= s2) ? s1 : s2;
        if (file_name == NULL) {
            SDL_Log("Must specify name under which to send file with --filename (-fn).\n");
        }
    }

    printf("Starting...");
    BLAST_Sender *sender = BLAST_CreateSender(port, receiver_address, receiver_port, file_path, file_name, record_size, max_records_per_packet, packet_loss);
    int progress_percent = 0;
    float progress_bins[40];
    int progress_bin_lims[40]; progress_bin_lims[0] = -1;
    char progress_string[] = "[                                        ] (%3d%%)";
    while (sender->records_sent == NULL) {
        // wait
    }
    unsigned long long ns_start = SDL_GetTicks();
    while (sender->state != BLAST_SENDERSTATE_SENT_DISCONNECT) {
        if (progress_bin_lims[0] == -1) {
            for (int i = 0; i < 40; ++i) {
                progress_bin_lims[i] = (sender->records_count * (i + 1)) / 40;
            }
        }
        progress_percent = (100 * sender->records_sent_count) / sender->records_count;
        for (int i = 0; i < 40; ++i) {
            progress_bins[i] = 0.0f;
        }
        for (int i = 0; i < sender->records_sent_count; ++i) {
            int r = sender->records_sent[i];
            int j = 0;
            for (int j = 0; j < 40; ++j) {
                if (r < progress_bin_lims[j+1]) { break; }
            }
            progress_bins[j] += 1.0f;
            // i have decided that i don't care about downsampling anymore. if you have less than 40 records to send idc the display can be buggy. you'll live.
        }
        for (int i = 0; i < 40; ++i) {
            int record_l = (sender->records_count*i)/40;
            int record_r = (sender->records_count*(i+1))/40;
            progress_bins[i] /= (record_r - record_l);
            if (progress_bins[i] == 0.0f) { progress_string[i+1] = ' '; }
            else if (progress_bins[i] < 0.5f) { progress_string[i+1] = '.'; }
            else if (progress_bins[i] < 1.0f) { progress_string[i+1] = 'x'; }
            else if (progress_bins[i] == 1.0f) { progress_string[i+1] = 'X'; }
            else { progress_string[i+1] = '?'; }
        }
        printf("\x1b[2K\r");
        fflush(stdout);
        printf(progress_string, progress_percent);
    }
    unsigned long long ns_end = SDL_GetTicks();
    printf("\nDone!\nRecords Lost: %d\nTime: %llu ms\n", sender->records_lost_count, ns_end - ns_start);

    NET_Quit();

    return 0;
}