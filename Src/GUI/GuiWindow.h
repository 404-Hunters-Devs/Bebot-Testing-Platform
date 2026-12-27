#pragma once

#include <string>
#include <vector>

#include "imgui.h"
#include "EnvSettings.h"
#include "../Docker/DockerManager.h"

class GuiWindow {
public:
    void CreateImGuiWindow(EnvSettings& env);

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

    void ApplyStyle();
    void Toolbar();
    void ScenePanel(EnvSettings& env);
    void ChatPanel(EnvSettings& env);
    void StatsPanel(EnvSettings& env);
};