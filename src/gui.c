#include <SDL3/SDL.h>
#include <SDL3/SDL_render.h>
#include <SDL3_net/SDL_net.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "sender.h"
#include "receiver.h"

bool RenderRectImmediate(SDL_Renderer *renderer, float x, float y, float w, float h) {
    SDL_FRect rect = {x, y, w, h};
    return SDL_RenderRect(renderer, &rect);
}

bool RenderFillRectImmediate(SDL_Renderer *renderer, float x, float y, float w, float h) {
    SDL_FRect rect = {x, y, w, h};
    return SDL_RenderFillRect(renderer, &rect);
}

bool RenderTextImmediate(SDL_Renderer *renderer, TTF_TextEngine *engine, TTF_Font *font, const char *text, float x, float y) {
    unsigned char r, g, b, a;
    SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a);
    TTF_Text *tmp_text = TTF_CreateText(engine, font, text, 0);
    TTF_SetTextColor(tmp_text, r, g, b, a);
    bool success = TTF_DrawRendererText(tmp_text, x, y);
    TTF_DestroyText(tmp_text);
    return success;
}

int main(int argc, char **argv) {
    bool active = true;
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Event event;

    TTF_TextEngine *textengine;
    TTF_Font *font;

    BLAST_Receiver *receivers[8];
    BLAST_Sender *senders[8];

    SDL_SystemCursor syscursor = SDL_SYSTEM_CURSOR_DEFAULT, syscursor_last = SDL_SYSTEM_CURSOR_DEFAULT;

    SDL_Init(SDL_INIT_VIDEO);
    NET_Init();
    TTF_Init();

    SDL_CreateWindowAndRenderer("BLAST", 1280, 720, SDL_WINDOW_HIDDEN, &window, &renderer);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    textengine = TTF_CreateRendererTextEngine(renderer);
    font = TTF_OpenFont("ARIAL.TTF", 24);
    if (font == NULL) {
        SDL_Log("ERROR: %s", SDL_GetError());
    }

    bool popup_receiver = false;
    bool popup_sender = false;

    bool press_add_receiver = false;
    bool press_add_sender = false;

    SDL_ShowWindow(window);
    while (active) {
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        if (popup_receiver) {

                        } else if (popup_sender) {

                        } else {
                            if (!press_add_receiver && 639-32 <= event.button.x && event.button.x < 639-32+24 && 8 <= event.button.y && event.button.y < 8+24) {
                                press_add_receiver = true;
                            }
                            if (!press_add_sender && 1280-32 <= event.button.x && event.button.x < 1280-32+24 && 8 <= event.button.y && event.button.y < 8+24) {
                                press_add_sender = true;
                            }
                        }
                    }
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_UP: {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        if (popup_receiver) {

                        } else if (popup_sender) {

                        } else {
                            if (press_add_receiver && 639-32 <= event.button.x && event.button.x < 639-32+24 && 8 <= event.button.y && event.button.y < 8+24) {
                                popup_receiver = true;
                                press_add_receiver = false;
                            }
                            if (press_add_sender && 1280-32 <= event.button.x && event.button.x < 1280-32+24 && 8 <= event.button.y && event.button.y < 8+24) {
                                popup_sender = true;
                                press_add_sender = false;
                            }
                        }
                    }
                    break;
                }
                case SDL_EVENT_WINDOW_FOCUS_LOST: {
                    break;
                }
                case SDL_EVENT_QUIT: {
                    active = false;
                    break;
                }
            }
        }

        float mouse_x, mouse_y;
        SDL_GetMouseState(&mouse_x, &mouse_y);

        syscursor = SDL_SYSTEM_CURSOR_DEFAULT;

        if (popup_receiver) {

        } else if (popup_sender) {
            
        } else {
            if (639-32 <= mouse_x && mouse_x < 639-32+24 && 8 <= mouse_y && mouse_y < 8+24) {
                syscursor = SDL_SYSTEM_CURSOR_POINTER;
            }
            if (1280-32 <= mouse_x && mouse_x < 1280-32+24 && 8 <= mouse_y && mouse_y < 8+24) {
                syscursor = SDL_SYSTEM_CURSOR_POINTER;
            }
        }

        if (syscursor != syscursor_last) {
            SDL_SetCursor(SDL_CreateSystemCursor(syscursor));
            syscursor_last = syscursor;
        }

        SDL_SetRenderDrawColor(renderer, 63, 63, 63, 255);
        SDL_RenderClear(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        RenderFillRectImmediate(renderer, 639, 0, 2, 720);

        RenderTextImmediate(renderer, textengine, font, "Receivers", 8, 6);
        if (press_add_receiver) {
            SDL_SetRenderDrawColor(renderer, 31, 31, 31, 255);
            RenderFillRectImmediate(renderer, 639-32, 8, 24, 24);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        }
        RenderRectImmediate(renderer, 639-32, 8, 24, 24);
        RenderTextImmediate(renderer, textengine, font, "+", 639-32+5, 6);

        for (int i = 0; i < 4; ++i) {
            if (receivers[i] != NULL) {
                float _x = 8;
                float _y = 40+170*i;
                RenderRectImmediate(renderer, _x, _y, 639-16, 162);
            }
        }

        RenderTextImmediate(renderer, textengine, font, "Senders", 641+8, 6);
        if (press_add_sender) {
            SDL_SetRenderDrawColor(renderer, 31, 31, 31, 255);
            RenderFillRectImmediate(renderer, 1280-32, 8, 24, 24);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        }
        RenderRectImmediate(renderer, 1280-32, 8, 24, 24);
        RenderTextImmediate(renderer, textengine, font, "+", 1280-32+5, 6);

        for (int i = 0; i < 4; ++i) {
            if (senders[i] != NULL) {
                float _x = 641+8;
                float _y = 40+170*i;
                RenderRectImmediate(renderer, _x, _y, 639-16, 162);
            }
        }

        if (popup_receiver) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 127);
            RenderFillRectImmediate(renderer, 0, 0, 1280, 720);
        }

        if (popup_sender) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 127);
            RenderFillRectImmediate(renderer, 0, 0, 1280, 720);
        }

        SDL_RenderPresent(renderer);
    }
    SDL_HideWindow(window);

    TTF_CloseFont(font);
    TTF_DestroyRendererTextEngine(textengine);

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    TTF_Quit();
    NET_Quit();
    SDL_Quit();

    return 0;
}