#include "receiver.h"
#include <stdio.h>
#include <SDL3_net/SDL_net.h>

int main(int argc, char **argv) {
    unsigned short port = 0;
    int packet_loss = 0;

    NET_Init();

    for (int i = 1; i + 1 < argc; i += 2) {
        if (SDL_strcmp(argv[i], "--port") == 0 || SDL_strcmp(argv[i], "-p") == 0) {
            port = atoi(argv[i+1]);
        }
        if (SDL_strcmp(argv[i], "--packetloss") == 0 || SDL_strcmp(argv[i], "-pl") == 0) {
            packet_loss = atoi(argv[i+1]);
        }
    }

    if (port == 0) {
        SDL_Log("Must specify port to send from with --port (-p).\n");
        return -1;
    }

    printf("Starting...");
    BLAST_Receiver *receiver = BLAST_CreateReceiver(port, packet_loss);
    int progress_percent = 0;
    float progress_bins[40];
    int progress_bin_lims[40]; progress_bin_lims[0] = -1;
    char progress_string[] = "[                                        ] (%3d%%)";
    while (receiver->records_written == NULL) {
        // wait
    }
    unsigned long long ns_start = SDL_GetTicks();
    while (receiver->state != BLAST_RECEIVERSTATE_RECEIVED_DISCONNECT) {
        if (progress_bin_lims[0] == -1) {
            for (int i = 0; i < 40; ++i) {
                progress_bin_lims[i] = (receiver->records_count * (i + 1)) / 40;
            }
        }
        progress_percent = (100 * receiver->records_written_count) / receiver->records_count;
        for (int i = 0; i < 40; ++i) {
            progress_bins[i] = 0.0f;
        }
        for (int i = 0; i < receiver->records_written_count; ++i) {
            int r = receiver->records_written[i];
            int j = 0;
            for (int j = 0; j < 40; ++j) {
                if (r < progress_bin_lims[j+1]) { break; }
            }
            progress_bins[j] += 1.0f;
            // i have decided that i don't care about downsampling anymore. if you have less than 40 records to send idc the display can be buggy. you'll live.
        }
        for (int i = 0; i < 40; ++i) {
            int record_l = (receiver->records_count*i)/40;
            int record_r = (receiver->records_count*(i+1))/40;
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
    printf("\nDone!\nTime: %llu ms\n", ns_end - ns_start);

    NET_Quit();

    return 0;
}