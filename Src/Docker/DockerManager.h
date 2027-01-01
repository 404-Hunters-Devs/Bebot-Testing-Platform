#ifndef DOCKERMANAGER_H
#define DOCKERMANAGER_H

#include <iostream>
#include "curl/curl.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <cstdint>
#include <thread>
#include <functional>
#include <atomic>
#include <regex>

class DockerManager {

    enum stats
    {
        Building,
        NotBuilding,
        BuildSucceeded,
        BuildFailed
    };
    std::atomic<stats>currentStat = NotBuilding;
    std::string containerID;
    using json = nlohmann::json;

    void BuildContainer();
    void StartContainer();
    void StopContainer();
    void DeleteContainer();
    void BuildWorker(std::stop_token tok);
    void GetStats();
    float ExtractBuildProgress(const std::string& line);
    void StreamRequest(const std::string& method, const std::string& endpoint, const std::string& body, std::function<void(const std::string&)> callback);

    static size_t StreamWriteCallback(char* contents, size_t size, size_t nmemb, void* userData);

    std::chrono::steady_clock::time_point LastStatsUpdate = std::chrono::steady_clock::now();
    const std::chrono::seconds StatsInterval{20};

    CURLcode PerformCurlRequest(
        CURL* curl,
        const std::string& endpoint,
        const std::string& socketPath,
        const std::string& method,
        const std::string& body,
        curl_write_callback writeFunc,
        void* writeData,
        long timeoutMs
    );
    std::string Request(
        const std::string& method,
        const std::string& endpoint,
        const std::string& body
        );
    static size_t WriteCallback(
        char* contents,
        size_t size,
        size_t nmemb,
        void* userData);

    std::jthread worker;
    std::atomic<float> x = 0.0f;

public:
    bool IsBuilding() const { return currentStat == Building; }
    enum actions
    {
        Build,
        Start,
        Stop,
        Delete,
        stats
    };


    int RamLimit = 2;
    int CoreLimit = 2;

    float progress = 0.0;

    void PerformAction(actions action);
    void BuildProgress(const std::string& line);
    DockerManager();
    ~DockerManager();


};

#endif //DOCKERMANAGER_H
