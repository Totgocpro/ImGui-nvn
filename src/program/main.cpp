#include "fs.h"
#include "imgui_backend/imgui_impl_nvn.hpp"
#include "lib.hpp"
#include "logger/Logger.hpp"
#include "patches.hpp"

#include "helpers/InputHelper.h"
#include "imgui_nvn.h"

#include "ExceptionHandler.h"

#include "CGame/CGameState.h"

void DrawDebugWindow() {
    ImGui::Begin("Gamepad Visualizer");

    ImGuiIO& Io = ImGui::GetIO();
    if (!(Io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad)) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Warning: ImGuiConfigFlags_NavEnableGamepad is not set!");
        ImGui::Separator();
    }

    // Helper pour corriger l'indexation du tableau KeysData (Touche - 512)
    auto GetAnalog = [&Io](ImGuiKey key) -> float { return Io.KeysData[key - ImGuiKey_NamedKey_BEGIN].AnalogValue; };

    // Compute analog stick directions (CORRIGÉ)
    float LeftStickX = GetAnalog(ImGuiKey_GamepadLStickRight) - GetAnalog(ImGuiKey_GamepadLStickLeft);
    float LeftStickY = GetAnalog(ImGuiKey_GamepadLStickDown) - GetAnalog(ImGuiKey_GamepadLStickUp);

    float RightStickX = GetAnalog(ImGuiKey_GamepadRStickRight) - GetAnalog(ImGuiKey_GamepadRStickLeft);
    float RightStickY = GetAnalog(ImGuiKey_GamepadRStickDown) - GetAnalog(ImGuiKey_GamepadRStickUp);

    float LeftTrigger = GetAnalog(ImGuiKey_GamepadL2);
    float RightTrigger = GetAnalog(ImGuiKey_GamepadR2);

    // Pack stick values into proper 2D arrays for SliderFloat2
    float LeftStickPos[2] = {LeftStickX, LeftStickY};
    float RightStickPos[2] = {RightStickX, RightStickY};

    // Display Analog Inputs
    if (ImGui::CollapsingHeader("Analog Inputs", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("Left Stick  : X=%.2f, Y=%.2f", LeftStickX, LeftStickY);

        // Pass proper 2-element array to SliderFloat2
        ImGui::BeginDisabled(true);
        ImGui::SliderFloat2("Left Stick Preview", LeftStickPos, -1.0f, 1.0f);
        ImGui::EndDisabled();

        ImGui::Text("Right Stick : X=%.2f, Y=%.2f", RightStickX, RightStickY);

        ImGui::BeginDisabled(true);
        ImGui::SliderFloat2("Right Stick Preview", RightStickPos, -1.0f, 1.0f);
        ImGui::EndDisabled();

        ImGui::ProgressBar(LeftTrigger, ImVec2(-1.0f, 0.0f), "L2 / LT");
        ImGui::ProgressBar(RightTrigger, ImVec2(-1.0f, 0.0f), "R2 / RT");
    }

    // Display Digital Buttons
    if (ImGui::CollapsingHeader("Buttons", ImGuiTreeNodeFlags_DefaultOpen)) {
        struct GamepadButton {
            const char* Name;
            ImGuiKey Key;
        };

        const GamepadButton Buttons[] = {{"Face Down (A / Cross)", ImGuiKey_GamepadFaceDown},
                                         {"Face Right (B / Circle)", ImGuiKey_GamepadFaceRight},
                                         {"Face Left (X / Square)", ImGuiKey_GamepadFaceLeft},
                                         {"Face Up (Y / Triangle)", ImGuiKey_GamepadFaceUp},
                                         {"D-Pad Up", ImGuiKey_GamepadDpadUp},
                                         {"D-Pad Down", ImGuiKey_GamepadDpadDown},
                                         {"D-Pad Left", ImGuiKey_GamepadDpadLeft},
                                         {"D-Pad Right", ImGuiKey_GamepadDpadRight},
                                         {"L1 / LB", ImGuiKey_GamepadL1},
                                         {"R1 / RB", ImGuiKey_GamepadR1}, // Fixed key mapping
                                         {"L3 (Left Stick Click)", ImGuiKey_GamepadL3},
                                         {"R3 (Right Stick Click)", ImGuiKey_GamepadR3},
                                         {"Start / Menu", ImGuiKey_GamepadStart},
                                         {"Back / View", ImGuiKey_GamepadBack},
                                         {"L2 / LT", ImGuiKey_GamepadL2},
                                         {"R2 / RT", ImGuiKey_GamepadR2}};

        if (ImGui::BeginTable("GamepadButtonTable", 2, ImGuiTableFlags_SizingFixedSame)) {
            for (const auto& Button : Buttons) {
                ImGui::TableNextColumn();
                bool IsPressed = ImGui::IsKeyDown(Button.Key);

                if (IsPressed) {
                    ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "[X] %s", Button.Name);
                } else {
                    ImGui::TextDisabled("[ ] %s", Button.Name);
                }
            }
            ImGui::EndTable();
        }
    }

    ImGui::End();
}

extern "C" void exl_main(void* x0, void* x1) {
    /* Setup hooking enviroment. */
    exl::hook::Initialize();

    nn::os::SetUserExceptionHandler(exception_handler, nullptr, 0, nullptr);

    runCodePatches();

    // ImGui Hooks
    nvnImGui::InstallHooks();

    nvnImGui::addDrawFunc(DrawDebugWindow);

    nvnImGui::addDrawFunc([]() { ImGui::ShowDemoWindow(); });
}

extern "C" NORETURN void exl_exception_entry() {
    /* TODO: exception handling */
    EXL_ABORT(0x420);
}