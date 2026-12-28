//
// Created by Ali Hamdy on 13/12/2026.
//

#ifndef DOCKERMANAGER_H
#define DOCKERMANAGER_H


#include <iostream>
#include "curl/curl.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <cstdint>
#include <thread>
class DockerManager {

    enum stats
    {
        Building,
        NotBuilding,
        BuildSucceeded,
        BuildFailed
    };
    stats currentStat = NotBuilding;
    const std::string SocketPath = "/Users/alihamdy/.colima/default/docker.sock";
    std::string containerID;
    using json = nlohmann::json;

    void BuildContainer();
    void StartContainer();
    void StopContainer();
    void DeleteContainer();
    void BuildWorker();
    void GetStats();

    std::chrono::steady_clock::time_point LastStatsUpdate = std::chrono::steady_clock::now();
    const std::chrono::seconds StatsInterval{20};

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


public:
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

    void PerformAction(actions action);
    DockerManager();
    ~DockerManager();


};



#endif //DOCKERMANAGER_H
