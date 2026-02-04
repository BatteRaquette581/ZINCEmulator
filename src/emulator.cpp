#include <emulator.hpp>

#include <format>
#include <iostream>
#include <memory.h>


using namespace emulator;

uint16_t emulator::read_register(uint16_t index) {
    uint16_t value;
    mutex.lock();
    switch (index) {
        case 0:  value = A;  break;
        case 1:  value = B;  break;
        case 2:  value = C;  break;
        case 3:  value = D;  break;
        case 4:  value = IP; break;
        case 5:  value = SS; break;
        case 6:  value = SO; break;
        case 7:  value = MS; break;
        case 8:  value = VS; break;
        case 9:  value = I;  break;
        case 10: value = O;  break;
        case 11: value = ST; break;
        default: throw std::invalid_argument(std::format("emulator::read_register: invalid register index {}", index));
    }
    mutex.unlock();
    return value;
}

void emulator::write_register(uint16_t index, uint16_t value) {
    mutex.lock();
    switch (index) {
        case 0: A = value; break;
        case 1: B = value; break;
        case 2: C = value; break;
        case 3: D = value; break;
        case 4: IP = value; break;
        case 5: SS = value; break;
        case 6: SO = value; break;
        case 7: MS = value; break;
        case 8: VS = value; break;
        case 9: I = value; break;
        case 10: O = value; break;
        case 11: ST = value; break;
        default: throw std::invalid_argument(std::format("emulator::write_register: invalid register index {}", index));
    }
    mutex.unlock();
}

uint16_t emulator::read_u16(uint16_t addr) {
    uint16_t value;
    mutex.lock();
    [[likely]] if (addr < BUFFER_SIZE - 1) {
        value = buffer[addr + 1] << 8 | buffer[addr];
    } else {
        value = buffer[addr];
    }
    mutex.unlock();
    return value;
}

void emulator::write_u16(uint16_t addr, uint16_t value) {
    mutex.lock();
    buffer[addr] = value & 0b11111111;
    if (addr < BUFFER_SIZE - 1) {
        buffer[addr + 1] = value >> 8;
    }
    mutex.unlock();
}

void emulator::setup_state(SDL_Renderer *renderer) {
    mutex.lock();
    draw_texture = false;
    loaded = false;
    regenerate_texture = false;
    running = false;
    waiting_for_keypress = false;
    memset(buffer, 0, sizeof(buffer));
    video_mode = 0;
    if (texture != nullptr) SDL_DestroyTexture(texture);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_TARGET, (int) resolutions[video_mode].w, (int) resolutions[video_mode].h);
    A = 0;
    B = 0;
    C = 0;
    D = 0;
    IP = 0;
    SS = 16384;
    SO = 0;
    MS = 32768;
    VS = 0;
    I = 0;
    O = 0;
    ST = 0;
    mutex.unlock();
}

#define trivial_operation(n, operator) case n: { \
    write_register(c, read_a(a, flags) operator read_b(b, flags)); \
    break; }

#define trivial_jump(n, operator) case n: { \
    if (read_a(a, flags) operator read_b(b, flags)) { \
        mutex.lock(); \
        IP = read_c(c, flags) - 1; \
        mutex.unlock(); \
    } \
    break; \
}

bool emulator::tick() {
    uint16_t instruction = read_u16(IP << 3);
    uint16_t a           = read_u16((IP << 3) + 2);
    uint16_t b           = read_u16((IP << 3) + 4);
    uint16_t c           = read_u16((IP << 3) + 6);
    uint16_t opcode      = instruction & OPCODE_MASK;
    uint16_t flags       = instruction & FLAGS_MASK;

    switch (opcode) {
        case 0: // mov
        {
            write_register(b, read_a(a, flags));
            break;
        }
        case 1: // add
        {
            uint32_t value = ((uint32_t) read_a(a, flags)) + ((uint32_t) read_b(b, flags));
            write_register(c, (uint16_t) value);
            if (value >= 65536) {
                mutex.lock();
                ST |= 0b10;
                mutex.unlock();
            }
            break;
        }
        trivial_operation(2, -)
        case 3: // mul
        {
            uint32_t value = ((uint32_t) read_a(a, flags)) * ((uint32_t) read_b(b, flags));
            mutex.lock();
            C = value >> 16;
            D = value & 0b1111111111111111;
            mutex.unlock();
            break;
        }
        trivial_operation(4, &)
        trivial_operation(5, |)
        trivial_operation(6, ^)
        case 7: // not
        {
            write_register(b, ~read_a(a, flags));
            break;
        }
        case 8: // jmp
        {
            mutex.lock();
            IP = read_c(c, flags) - 1;
            mutex.unlock();
            break;
        }
        trivial_jump(9, <)
        trivial_jump(10, <=)
        trivial_jump(11, >)
        trivial_jump(12, >=)
        trivial_jump(13, ==)
        trivial_jump(14, !=)
        case 15: // save
        {
            write_u16(read_a(a, flags), read_b(b, flags));
            break;
        }
        case 16: // load
        {
            write_register(b, read_u16(read_a(a, flags)));
            break;
        }
        case 17: // push
        {
            mutex.lock();
            uint16_t addr = SS + SO;
            uint16_t ms_value = MS;
            mutex.unlock();
            if (addr != ms_value) {
                write_u16(addr, read_a(a, flags));
                mutex.lock();
                SO += 2;
                mutex.unlock();
            }
            break;
        }
        case 18: // pop
        {
            mutex.lock();
            uint16_t addr = SS + SO;
            mutex.unlock();
            write_register(a, read_u16(addr));
            mutex.lock();
            if (SO != 0) {
                SO -= 2;
            }
            mutex.unlock();
            break;
        }
        case 19: // halt
        {
            mutex.lock();
            emulator::loaded = false;
            mutex.unlock();
            return true;
        }
        trivial_operation(20, <<)
        trivial_operation(21, >>)
        case 22: // int
        {
            uint16_t interrupt = read_a(a, flags);
            switch (interrupt) {
                case 1: {
                    waiting_for_keypress = true;
                    break;
                }
                case 2: {
                    mutex.lock();
                    draw_texture = true;
                    break;
                }
                case 3: {
                    if (A != 0) {
                        std::cerr << "unknown video mode: " << A << std::endl;
                        return true;
                    }
                    video_mode = A;
                    mutex.lock();
                    regenerate_texture = true;
                    break;
                }
                case 4: {
                    mutex.lock();
                    IP++;
                    mutex.unlock();
                    return true;
                }
                default: {
                    std::cerr << "unknown interrupt: " << interrupt << std::endl;
                    return true;
                }
            }
            break;
        }
        case 23: // dsave
        {
            uint16_t addr = read_a(a, flags);
            write_u16(addr,     read_b(b, flags));
            write_u16(addr + 2, read_c(c, flags));
            break;
        }
        default: {
            std::cerr << "unknown opcode: " << opcode << std::endl;
            return true;
        }
    }

    mutex.lock();
    IP++;
    mutex.unlock();
    return false;
}

void emulator::loop() {
    while (running) {
        if (tick()) {
            mutex.lock();
            running = false;
            mutex.unlock();
        }
    }
}

void render_texture(SDL_Renderer *renderer) {
    switch (video_mode) {
        case 0: {
            
        }
    }
}
