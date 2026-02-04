#include <iostream>
#include <thread>

#include <imgui/imgui.h>
#include <imgui/imstb_textedit.h>
#include <imgui/imgui_impl_sdl3.h>
#include <imgui/imgui_impl_sdlrenderer3.h>
#include <imgui/imgui_internal.h>
#include <imgui/imgui_memory_editor.h>
#include <SDL3/SDL.h>

#include <assembler.hpp>
#include <config.hpp>
#include <emulator.hpp>


int main() {
    SDL_Renderer *renderer = nullptr;
    int return_code = 0;
    SDL_Window *window = nullptr;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return_code = 1;
        std::cerr << "Failed to initialize SDL3: " << SDL_GetError() << std::endl;
        goto cleanup;
    }

    window = SDL_CreateWindow(TITLE, WINDOW_WIDTH, WINDOW_HEIGHT, 0);
    if (window == nullptr) {
        return_code = 1;
        std::cerr << "Failed to create a window: " << SDL_GetError() << std::endl;
        goto cleanup;
    }
    renderer = SDL_CreateRenderer(window, nullptr);
    if (renderer == nullptr) {
        return_code = 1;
        std::cerr << "Failed to create a renderer: " << SDL_GetError() << std::endl;
        goto cleanup;
    }
    SDL_SetRenderVSync(renderer, true);

    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();
        ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
        ImGui_ImplSDLRenderer3_Init(renderer);

        emulator::setup_state(renderer);
        char *assembly_editor_buffer = new char[ASSEMBLY_EDITOR_BUFFER_SIZE];
        assembly_editor_buffer[0] = '\0';
        size_t assembly_editor_column = 0;
        size_t assembly_editor_line = 0;
        SDL_Event event;
        MemoryEditor memory_editor;
        memory_editor.PreviewDataType = ImGuiDataType_U16;
        memory_editor.PreviewEndianness = 1;
        memory_editor.ReadOnly = true;
        bool running = true;
        while (running) {
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT) {
                    running = false;
                }
                if (emulator::waiting_for_keypress && event.type == SDL_EVENT_KEY_DOWN) {
                    emulator::mutex.lock();
                    emulator::B = (uint16_t) event.key.key;
                    emulator::waiting_for_keypress = false;
                    emulator::mutex.unlock();
                }
            }

            if (emulator::draw_texture) {
                SDL_RenderTexture(renderer, emulator::texture, nullptr, &emulator::resolutions[emulator::video_mode]);
                emulator::draw_texture = false;
                emulator::mutex.unlock();
            }

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();

            if (ImGui::BeginMainMenuBar()) {
                ImGui::MenuItem("Open Assembly File", "Ctrl+O");
                if (emulator::loaded) {
                    if (emulator::running) {
                        if (ImGui::MenuItem("Pause", "Ctrl+R")) {
                            emulator::mutex.lock();
                            emulator::running = false;
                            emulator::mutex.unlock();
                        }
                    } else if (ImGui::MenuItem("Continue", "Ctrl+R")) {
                        emulator::mutex.lock();
                        emulator::running = true;
                        emulator::mutex.unlock();
                        std::thread thread(emulator::loop, renderer);
                        thread.detach();
                    }
                } else if (ImGui::MenuItem("Run", "Ctrl+R")) {
                    bool error = assembler::assemble(assembly_editor_buffer);
                    emulator::loaded = !error;
                    emulator::running = !error;
                    if (!error) {
                        std::thread thread(emulator::loop, renderer);
                        thread.detach();
                    }
                }
                if (ImGui::MenuItem("Terminate", "Ctrl+T")) {
                    emulator::setup_state(renderer);
                }
                ImGui::EndMainMenuBar();
            }

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            if (ImGui::Begin(
                "Assembly Editor",
                nullptr,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
            )) {
                if (assembly_editor_line != 0) {
                    ImGui::Text("Line %llu, Column %llu", assembly_editor_line, assembly_editor_column + 1);
                }
                ImGui::InputTextMultiline(
                    ASSEMBLY_EDITOR_LABEL,
                    assembly_editor_buffer,
                    ASSEMBLY_EDITOR_BUFFER_SIZE,
                    ImGui::GetContentRegionAvail()
                );
                // horrible hack ahead...
                ImGuiInputTextState* state = ImGui::GetInputTextState(ImGui::GetItemID());
                if (state != nullptr) {
                    assembly_editor_column = 0;
                    assembly_editor_line = 1;
                    size_t char_i = 0;
                    size_t cursor = ((STB_TexteditState*) (state->Stb))->cursor;
                    char c;
                    while ((c = assembly_editor_buffer[char_i]) != '\0' && char_i++ < cursor) {
                        if (c == '\n') {
                            assembly_editor_line++;
                            assembly_editor_column = 0;
                        } else {
                            assembly_editor_column++;
                        }
                    }
                } else {
                    assembly_editor_line = 0;
                }
                ImGui::End();
            }
            ImGui::PopStyleVar();

            if (ImGui::Begin("Registers")) {
                emulator::mutex.lock();
                ImGui::Text("Loaded: %s", emulator::loaded ? "true" : "false");
                ImGui::Text("Running: %s", emulator::running ? "true" : "false");
                ImGui::Text("A: %d", emulator::A);
                ImGui::Text("B: %d", emulator::B);
                ImGui::Text("C: %d", emulator::C);
                ImGui::Text("D: %d", emulator::D);
                ImGui::Text("IP: %d", emulator::IP);
                ImGui::Text("SS: %d", emulator::SS);
                ImGui::Text("SO: %d", emulator::SO);
                ImGui::Text("MS: %d", emulator::MS);
                ImGui::Text("VS: %d", emulator::VS);
                ImGui::Text("I: %d", emulator::I);
                ImGui::Text("O: %d", emulator::O);
                ImGui::Text("ST: %d", emulator::ST);
                ImGui::End();
                emulator::mutex.unlock();
            }

            memory_editor.DrawWindow("Memory Viewer", emulator::buffer, BUFFER_SIZE);
            ImGui::Render();
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColorFloat(renderer, 0, 0, 0, 1);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            SDL_RenderPresent(renderer);
        }

        delete[] assembly_editor_buffer;
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }

cleanup:
    if (renderer != nullptr) SDL_DestroyRenderer(renderer);
    if (window != nullptr)   SDL_DestroyWindow(window);
    SDL_Quit();
    return return_code;
}
