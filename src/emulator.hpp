#pragma once

#include <cstdint>
#include <mutex>

#include <SDL3/SDL.h>

#include <config.hpp>


namespace emulator {
    inline std::mutex mutex;
    inline bool draw_texture = false;
    inline bool loaded = false;
    inline bool regenerate_texture = false;
    inline bool running = false;
    inline bool waiting_for_keypress = false;
    inline uint8_t buffer[BUFFER_SIZE] = {0};
    inline SDL_Texture *texture = nullptr;
    inline uint16_t video_mode = 0;
    inline uint16_t A = 0;
    inline uint16_t B = 0;
    inline uint16_t C = 0;
    inline uint16_t D = 0;
    inline uint16_t IP = 0;
    inline uint16_t SS = 16384;
    inline uint16_t SO = 0;
    inline uint16_t MS = 32768;
    inline uint16_t VS = 0;
    inline uint16_t I = 0;
    inline uint16_t O = 0;
    inline uint16_t ST = 0;

    const SDL_FRect resolutions[4] {
        SDL_FRect {.x = 0, .y = 0, .w = 80 * 8, .h = 25 * 16},
        SDL_FRect {.x = 0, .y = 0, .w = 160,    .h = 100},
        SDL_FRect {.x = 0, .y = 0, .w = 320,    .h = 200},
        SDL_FRect {.x = 0, .y = 0, .w = 640,    .h = 480},
    };
      
    #define OPCODE_MASK      0b0001111111111111
    #define FLAGS_MASK       0b1110000000000000
    #define IMMEDIATE_A_MASK 0b0010000000000000
    #define IMMEDIATE_B_MASK 0b0100000000000000
    #define IMMEDIATE_C_MASK 0b1000000000000000

    #define  read_a(value, flag) (flag & 0b0010000000000000 ? value : read_register(value))
    #define  read_b(value, flag) (flag & 0b0100000000000000 ? value : read_register(value))
    #define  read_c(value, flag) (flag & 0b1000000000000000 ? value : read_register(value))
    uint16_t read_register(uint16_t index);
    void     write_register(uint16_t index, uint16_t value);

    uint16_t read_u16(uint16_t addr);
    void     write_u16(uint16_t addr, uint16_t value);

    void setup_state(SDL_Renderer *renderer);
    bool tick();

    void loop();
    void render_texture(SDL_Renderer *renderer);
}
