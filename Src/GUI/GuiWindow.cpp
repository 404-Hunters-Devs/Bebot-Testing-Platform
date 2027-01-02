#include "GuiWindow.h"

namespace {
    constexpr float SIDE_WIDTH    = 300.0f;
    constexpr float BOTTOM_HEIGHT = 180.0f;

    const ImVec4 green (0.15f, 0.55f, 0.25f, 1.0f);
    const ImVec4 red   (0.70f, 0.20f, 0.20f, 1.0f);
    const ImVec4 yellow(0.90f, 0.81f, 0.20f, 1.0f);
    const ImVec4 blue  (0.45f, 0.75f, 1.00f, 1.0f);
    const ImVec4 grey  (0.80f, 0.80f, 0.80f, 1.0f);
}

void GuiWindow::ApplyStyle()
{
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = style.ChildRounding = style.GrabRounding = 6.0f;
    style.FramePadding = ImVec2(10, 6);
    style.ItemSpacing  = ImVec2(8, 8);
}

void GuiWindow::Toolbar(ProgressBar& bar)
{
    if (!ImGui::BeginMainMenuBar()) return;
    if (bar.startdrawing == true){
        bar.progress = Docker.GetProgress();
        if (Docker.currentStat == Docker.BuildSucceeded){
            bar.startdrawing = false;
        }
    }


    ImGui::TextUnformatted("Bebot Test");
    ImGui::Separator();
    ImGui::TextColored(ContainerRunning ? green : red, ContainerRunning ? "Running" : "Stopped");
    ImGui::Separator();

    ImGui::BeginDisabled(Docker.currentStat == Docker.Building);
    if (ImGui::Button("Build Image")) {
        if(!bar.startdrawing == true){bar.startdrawing = true; bar.progress = 0.0;}
        Docker.PerformAction(DockerManager::Build);
    }
    ImGui::EndDisabled();

    ImGui::BeginDisabled(Docker.currentStat == Docker.Building);
    const bool running = ContainerRunning;  
    const ImVec4 base = running ? red : green;
    const ImGuiCol ids[] = { ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive };
    const float shade[]  = { 1.0f, 1.25f, 0.8f };

    for (int i = 0; i < 3; ++i)
        ImGui::PushStyleColor(ids[i], ImVec4(base.x * shade[i], base.y * shade[i], base.z * shade[i], 1.0f));
    if (ImGui::Button(running ? "Stop###Power" : "Start###Power")) {
        ContainerRunning = !running;
        if (running) Docker.StopStatsThread();
        else Docker.StartStatsThread();
        Docker.PerformAction(running ? DockerManager::Stop : DockerManager::Start);
    }
    ImGui::PopStyleColor(3);
    ImGui::EndDisabled();

    if (ImGui::Button(OnlineContainer ? "Local###Mode" : "Online###Mode"))
        OnlineContainer = !OnlineContainer;

    if (ImGui::BeginMenu("Resources")) {
        ImGui::BeginDisabled(ContainerRunning);
        ImGui::SliderInt("RAM Limit",  &Docker.RamLimit,  1, 6, "%d GB");
        ImGui::SliderInt("Core Limit", &Docker.CoreLimit, 1, 6, "%d cores");
        ImGui::EndDisabled();
        ImGui::EndMenu();
    }

    ImGui::SameLine(ImGui::GetWindowWidth() - 80.0f);
    ImGui::Text("%.0f FPS", ImGui::GetIO().Framerate);

    ImGui::EndMainMenuBar();
}

void GuiWindow::ScenePanel(EnvSettings& env)
{
    ImGui::PushItemWidth(-100.0f);  

    ImGui::SeparatorText("Object");
    if (ImGui::Button("Spawn Random Object", ImVec2(-1.0f, 0.0f))) env.spawnRequested = true;

    ImGui::SeparatorText("Transform");
    const char* labels[] = { "Rotate X", "Rotate Y", "Rotate Z" };
    for (int i = 0; i < 3; ++i)
        ImGui::SliderFloat(labels[i], &env.rotation[i], 0.0f, 360.0f, "%.0f deg");
    ImGui::SliderFloat("Scale", &env.objectSize, 0.2f, 10.0f, "%.2fx");

    ImGui::SeparatorText("Scene");
    ImGui::SliderFloat("Bebot Size", &env.bebotSize, 1.0f, 10.0f, "%.1f");
    ImGui::SeparatorText("Background");
    ImGui::SetNextItemWidth(140);
    ImGui::ColorPicker3("##Background", env.background,
            ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140);
    ImGui::ColorPicker3("##BackgroundBottom", env.backgroundBottom,
            ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs);

    ImGui::PopItemWidth();
}

void GuiWindow::ChatPanel(EnvSettings&)
{
    const float footer = ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginChild("History", ImVec2(0, -footer), ImGuiChildFlags_Borders)) {
        for (const ChatMessage& msg : history) {
            ImGui::PushStyleColor(ImGuiCol_Text, msg.fromUser ? blue : grey);
            ImGui::TextWrapped("%s: %s", msg.fromUser ? "You" : "Bebot", msg.text.c_str());
            ImGui::PopStyleColor();
        }
        if (scrollToBottom || ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
            ImGui::SetScrollHereY(1.0f);
        scrollToBottom = false;
    }
    ImGui::EndChild();

    if (refocus) { ImGui::SetKeyboardFocusHere(); refocus = false; }
    ImGui::SetNextItemWidth(-130.0f);
    bool send = ImGui::InputTextWithHint("##Chat", "Type a message...", textBuffer,
                                         IM_ARRAYSIZE(textBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    send |= ImGui::Button("Send");
    ImGui::SameLine();
    if (ImGui::Button("Clear")) history.clear();

    if (send) {
        if (textBuffer[0] != '\0') {
            for (bool fromUser : { true, false })   // message, then the echo
                history.push_back({ fromUser, textBuffer });
            textBuffer[0] = '\0';
            scrollToBottom = true;
        }
        refocus = true;
    }
}

void GuiWindow::StatsPanel(EnvSettings&)
{
    if (!ImGui::BeginTable("StatsLayout", 3)) return;
    ImGui::TableSetupColumn("CPU", ImGuiTableColumnFlags_WidthFixed, 250.0f);
    ImGui::TableSetupColumn("RAM", ImGuiTableColumnFlags_WidthFixed, 250.0f);
    ImGui::TableSetupColumn("Log", ImGuiTableColumnFlags_WidthStretch);

    const char* names[]  = { "CPU", "RAM" };
    const float limits[] = { 100.0f * Docker.CoreLimit, 100.0f };

    for (int i = 0; i < 2; ++i) {
        float raw = (i == 0) ? Docker.cpuUsage : Docker.ramUsage;
        smoothed[i] = smoothed[i] * 0.8f + raw * 0.2f;
        usage[i][offset % SAMPLES] = smoothed[i];
        offset++;
        
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::Text("%s  %.1f%%", names[i], usage[i][(offset + SAMPLES - 1) % SAMPLES]);
        ImGui::PlotLines("##usage", usage[i], SAMPLES, offset, nullptr, 0.0f, limits[i], ImVec2(-1.0f, 80.0f));
        ImGui::PopID();
    }
    if (ImGui::Button("Get Stats")) Docker.PerformAction(DockerManager::status);

    ImGui::TableNextColumn();
    if (log.size() > MAX_LOG) log.erase(log.begin(), log.end() - MAX_LOG);

    if (ImGui::BeginChild("LogView", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
        ImGui::PushStyleColor(ImGuiCol_Text, yellow);
        for (const std::string& line : log)
            ImGui::TextWrapped("%s", line.c_str());
        ImGui::PopStyleColor();

        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
            ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
    ImGui::EndTable();
}

void GuiWindow::CreateImGuiWindow(EnvSettings& env , ProgressBar& bar)
{
    if (!styleApplied) { ApplyStyle(); styleApplied = true; }

    Toolbar(bar);  // first, so WorkPos/WorkSize exclude it

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 o = vp->WorkPos;
    const ImVec2 s = vp->WorkSize;
    const float sideHeight = s.y - BOTTOM_HEIGHT;

    struct Panel { const char* name; ImVec2 pos, size; void (GuiWindow::*draw)(EnvSettings&); };
    const Panel panels[] = {
        { "Scene", o,                              { SIDE_WIDTH, sideHeight }, &GuiWindow::ScenePanel },
        { "Chat",  { o.x + s.x - SIDE_WIDTH, o.y }, { SIDE_WIDTH, sideHeight }, &GuiWindow::ChatPanel  },
        { "Stats", { o.x, o.y + sideHeight },      { s.x, BOTTOM_HEIGHT },     &GuiWindow::StatsPanel },
    };
    constexpr ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;

    for (const Panel& panel : panels) {
        ImGui::SetNextWindowPos(panel.pos);
        ImGui::SetNextWindowSize(panel.size);
        if (ImGui::Begin(panel.name, nullptr, flags)) (this->*panel.draw)(env);
        ImGui::End();  
    }
}
