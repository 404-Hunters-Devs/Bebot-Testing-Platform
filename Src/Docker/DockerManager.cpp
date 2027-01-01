#include "DockerManager.h"
#include "HttpException.h"
#include <memory>
#include <cstdlib>
#include <stdexcept>
#include <cstring>
#include <regex>
#include <thread>
#include <algorithm>

void DockerManager::BuildWorker(std::stop_token tok) {
    if (tok.stop_requested()) return;
    try {
        StreamRequest("POST", "/v1.51/build?remote=https%3A%2F%2Fgithub.com%2Fyoboyali%2FBebot-Testing-Platform.git%23main%3ASrc%2FDocker&t=bebot-companion-robot:latest", "", [this](const std::string& line) {
            BuildProgress(line);
        });
    } catch (const std::exception& e) {
        std::cerr << "BuildWorker exception: " << e.what() << std::endl;
        currentStat = BuildFailed;
    }
}

void DockerManager::BuildContainer()
{   
    if (currentStat.exchange(Building) == Building){
        return;
    }
    currentStat = Building;
    worker = std::jthread([this](std::stop_token st) {BuildWorker(st);});
}

void DockerManager::StartContainer()
{
    int64_t ram  = (int64_t)RamLimit *  (1024 * 1024 * 1024);
    int64_t core = (int64_t)CoreLimit * 1000000000;
    json result;
    json config = {
        {"Image", "bebot-companion-robot"},
        {"HostConfig", {
            {"NetworkMode", "bridge"} , {"Memory" , ram} , {"MemorySwap" , ram} , {"NanoCpus" , core}
        }}
    };

    DeleteContainer();

    std::string response = Request(
        "POST",
        "/v1.51/containers/create?name=bebot-companion-robot",
        config.dump()
    );

    if (response.empty()) {
        std::cerr << "Error: Empty response from Docker daemon." << std::endl;
        return;
    }

    try {
        result = json::parse(response);
    } catch (const json::parse_error& e) {
        std::cerr << "JSON Parse Error: " << e.what() << "\nRaw response: " << response << std::endl;
    }

    containerID = result["Id"];
    Request("POST","/v1.51/containers/" + containerID + "/start" , "");
}

void DockerManager::StopContainer()
{
    Request("POST","/v1.51/containers/" + containerID + "/kill" , "");
}

void DockerManager::DeleteContainer()
{
    try {
        Request("DELETE", "/v1.51/containers/bebot-companion-robot?force=true", "");
    } catch (const HttpException& e) {
        if (e.getStatus() != 404) {
            throw;
        }
        // 404 treated as success
    }
}

void DockerManager::GetStats()
{
    auto Now = std::chrono::steady_clock::now();
    json result;
    if (Now - LastStatsUpdate >= StatsInterval)
    {
        LastStatsUpdate = Now;

        std::string response = Request(
            "GET",
            "/v1.51/containers/" + containerID +
            "/stats?stream=false&one-shot=true",
            ""
        );

        try
        {
            result = json::parse(response);
            
            if (result.contains("cpu_stats") && result.contains("precpu_stats") && result.contains("memory_stats")) {
                auto cpuTotal = result["cpu_stats"]["cpu_usage"]["total_usage"].get<uint64_t>();
                auto preCpuTotal = result["precpu_stats"]["cpu_usage"]["total_usage"].get<uint64_t>();
                float cpuDiff = std::max(0.0f, static_cast<float>(cpuTotal - preCpuTotal) / 10000000.0f);
                cpuUsage = std::min(cpuDiff, 100.0f);

                auto memUsage = result["memory_stats"]["usage"].get<uint64_t>();
                auto memLimit = result["memory_stats"]["limit"].get<uint64_t>();
                ramUsage = memLimit > 0 ? (static_cast<float>(memUsage) / memLimit) * 100.0f : 0.0f;
            }
        }
        catch (const json::parse_error& e)
        {
            std::cerr << e.what() << '\n';
        }
    }
}

CURLcode DockerManager::PerformCurlRequest(
    CURL* curl,
    const std::string& endpoint,
    const std::string& socketPath,
    const std::string& method,
    const std::string& body,
    curl_write_callback writeFunc,
    void* writeData,
    long timeoutMs)
{
    auto check_setopt = [](CURLcode rc, const char* msg) {
        if (rc != CURLE_OK) {
            throw std::runtime_error(std::string(msg) + ": " + curl_easy_strerror(rc));
        }
    };

    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(nullptr, &curl_slist_free_all);
    headers.reset(curl_slist_append(nullptr, "Content-Type: application/json"));
    if (!headers) {
        throw std::runtime_error("Failed to create CURL header list");
    }

    std::string url = "http://localhost" + endpoint;

    check_setopt(curl_easy_setopt(curl, CURLOPT_URL, url.c_str()), "CURLOPT_URL");
    check_setopt(curl_easy_setopt(curl, CURLOPT_UNIX_SOCKET_PATH, socketPath.c_str()), "CURLOPT_UNIX_SOCKET_PATH");
    check_setopt(curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str()), "CURLOPT_CUSTOMREQUEST");
    check_setopt(curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers.get()), "CURLOPT_HTTPHEADER");
    check_setopt(curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 10000L), "CURLOPT_CONNECTTIMEOUT_MS");
    check_setopt(curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeoutMs), "CURLOPT_TIMEOUT_MS");

    if (!body.empty()) {
        check_setopt(curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str()), "CURLOPT_POSTFIELDS");
        check_setopt(curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size())), "CURLOPT_POSTFIELDSIZE");
    }

    check_setopt(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFunc), "CURLOPT_WRITEFUNCTION");
    check_setopt(curl_easy_setopt(curl, CURLOPT_WRITEDATA, writeData), "CURLOPT_WRITEDATA");

    return curl_easy_perform(curl);
}

std::string DockerManager::Request(const std::string &method, const std::string &endpoint, const std::string &body)
{
    std::string socketPath = "/Users/alihamdy/.colima/default/docker.sock";

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    if (!curl) {
        throw std::runtime_error("Failed to create CURL handle");
    }

    std::string response;

    long timeoutMs = 30000;
    if (endpoint.rfind("/v1.51/build", 0) == 0) {
        timeoutMs = 0;
    }

    CURLcode res = PerformCurlRequest(
        curl.get(), endpoint, socketPath, method, body,
        WriteCallback, &response, timeoutMs
    );

    if (res != CURLE_OK) {
        throw std::runtime_error(std::string("Curl error: ") + curl_easy_strerror(res));
    }

    long http_code = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
    if (http_code < 200 || http_code >= 300) {
        throw HttpException(static_cast<int>(http_code), response);
    }

    return response;
}

struct StreamData {
    std::string buffer;
    std::function<void(const std::string&)> callback;
};

size_t DockerManager::StreamWriteCallback(char* contents, size_t size, size_t nmemb, void* userData) {
    auto* data = static_cast<StreamData*>(userData);
    size_t totalSize = size * nmemb;
    data->buffer.append(contents, totalSize);
    
    size_t pos = 0;
    while ((pos = data->buffer.find('\n')) != std::string::npos) {
        std::string line = data->buffer.substr(0, pos);
        data->buffer.erase(0, pos + 1);
        if (!line.empty()) {
            data->callback(line);
        }
    }
    return totalSize;
}

void DockerManager::StreamRequest(const std::string &method, const std::string &endpoint, const std::string &body, std::function<void(const std::string&)> callback)
{
    const char* envPath = std::getenv("DOCKER_SOCKET_PATH");
    //std::string socketPath = (envPath && *envPath) ? envPath : "/var/run/docker.sock";
    std::string socketPath = "/Users/alihamdy/.colima/default/docker.sock";

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    if (!curl) {
        throw std::runtime_error("Failed to create CURL handle");
    }

    StreamData streamData;
    streamData.callback = callback;

    CURLcode res = PerformCurlRequest(
        curl.get(), endpoint, socketPath, method, body,
        StreamWriteCallback, &streamData, 0L
    );

    if (res != CURLE_OK) {
        throw std::runtime_error(std::string("Curl error: ") + curl_easy_strerror(res));
    }

    if (!streamData.buffer.empty()) {
        streamData.callback(streamData.buffer);
    }
}


float DockerManager::ExtractBuildProgress(const std::string& line) {
    static const std::regex stepRegex(
        R"(Step\s+(\d+)\s*/\s*(\d+))"
    );

    std::smatch match;

    if (!std::regex_search(line, match, stepRegex)) {
        return -1.0f; 
    }

    int currentStep = std::stoi(match[1].str());
    int totalSteps = std::stoi(match[2].str());

    if (totalSteps <= 0) {
        return -1.0f;
    }
    float temp = (static_cast<float>(currentStep) / totalSteps);
    if (temp > -1){progress = temp;}
    return progress;
}


void DockerManager::BuildProgress(const std::string& line) {
    try {
        json j = json::parse(line);
        if (j.contains("error")) {
            currentStat = BuildFailed;
            std::cerr << "Build Error: " << j["error"].get<std::string>() << std::endl;
            progress = 0.0f;
            return;
        }
        
        std::string stream;
        if (j.contains("stream")) {
            stream = j["stream"].get<std::string>();
            ExtractBuildProgress(stream);
        } else if (j.contains("status")) {
            stream = j["status"].get<std::string>();
        }
        
        if (stream.find("Successfully") != std::string::npos) {
            currentStat = BuildSucceeded;
            progress = 1.0f;
            return;
        }
        
    } catch (...) {
        // Ignore parse errors for partial lines or non-JSON
    }
}

void DockerManager::PerformAction(actions action)
{
    try {
        switch (action) {
            case Build:
                BuildContainer();
                break;
            case Start:
                StartContainer();
                break;
            case Stop:
                StopContainer();
                break;
            case Delete:
                DeleteContainer();
                break;
            case status:
                GetStats();
                break;
        }
    } catch (const std::exception& e) {
        std::cerr << "PerformAction exception: " << e.what() << std::endl;
    }
}

DockerManager::DockerManager()
{
}

DockerManager::~DockerManager()
{
    StopStatsThread();
    try {
        Request("DELETE", "/v1.51/containers/bebot-companion-robot?force=true", "");
    } catch (const std::exception& e) {
        std::cerr << "Destructor exception: " << e.what() << std::endl;
    }
}

void DockerManager::StartStatsThread() {
    if (statsWorker.joinable()) return;
    statsWorker = std::jthread([this](std::stop_token tok) { StatsWorker(tok); });
}

void DockerManager::StopStatsThread() {
    if (statsWorker.joinable()) {
        statsWorker.request_stop();
        statsWorker.join();
    }
}

void DockerManager::StatsWorker(std::stop_token tok) {
    while (!tok.stop_requested()) {
        GetStats();
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

size_t DockerManager::WriteCallback(char* contents, size_t size, size_t nmemb, void* userData)
{
    size_t totalSize = size * nmemb;
    try {
        auto* response = static_cast<std::string*>(userData);
        const size_t maxSize = 16 * 1024 * 1024; // 16 MB
        if (response->size() >= maxSize) {
            return 0; // abort
        }
        size_t remaining = maxSize - response->size();
        size_t toAppend = (totalSize <= remaining) ? totalSize : remaining;
        response->append(contents, toAppend);
        if (toAppend < totalSize) {
            return 0; // abort if truncated
        }
        return totalSize;
    } catch (...) {
        return 0;
    }
}
