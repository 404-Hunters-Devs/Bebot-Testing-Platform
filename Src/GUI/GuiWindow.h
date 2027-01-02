#pragma once

#include <string>
#include <vector>

#include "imgui.h"
#include "EnvSettings.h"
#include "raylib.h"
#include "rlImGui.h"
#include "../Docker/DockerManager.h"

class GuiWindow {
public:
    void CreateImGuiWindow(EnvSettings& env , ProgressBar& bar);

private:
    struct ChatMessage { bool fromUser; std::string text; };

    static constexpr int    SAMPLES = 60;
    static constexpr size_t MAX_LOG = 200;

    DockerManager Docker;
    bool ContainerRunning = false;
    bool OnlineContainer  = false;
    bool styleApplied     = false;

    std::vector<ChatMessage> history;
    char textBuffer[256] = "";
    bool scrollToBottom  = false;
    bool refocus         = false;

    std::vector<std::string> log;
    float usage[2][SAMPLES] = {};   
    int   offset = 0;               
    float smoothed[2] = {0.0f, 0.0f};               

    void ApplyStyle();
    void Toolbar(ProgressBar& bar);
    void ScenePanel(EnvSettings& env);
    void ChatPanel(EnvSettings& env);
    void StatsPanel(EnvSettings& env);
};
