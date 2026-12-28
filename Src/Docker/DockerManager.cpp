//
// Created by Ali Hamdy on 13/12/2026.
//

#include "DockerManager.h"

void DockerManager::BuildWorker(){

    currentStat = Building;
    json result;
    std::string response = Request("POST" , "/v1.51/build?remote=https%3A%2F%2Fgithub.com%2Fyoboyali%2FBebot-Testing-Platform.git%23main%3ASrc%2FDocker&t=bebot-companion-robot:latest","");
        if (response.empty()) {
        std::cerr << "Error: Empty response from Docker daemon." << std::endl;
        return;
    }

    try {
        result = json::parse(response);
    } catch (const json::parse_error& e) {
        std::cerr << "JSON Parse Error: " << e.what() << "\nRaw response: " << response << std::endl;
    }

}
void DockerManager::BuildContainer()
{   
    if (currentStat == Building){
        return;
    }

    worker = std::jthread(&DockerManager::BuildWorker , this);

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
    Request("DELETE", "/v1.51/containers/bebot-companion-robot?force=true", "");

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
        }
        catch (const json::parse_error& e)
        {
            std::cerr << e.what() << '\n';
        }
    }
}

std::string DockerManager::Request(const std::string &method, const std::string &endpoint, const std::string &body)
{
        CURL* curl = curl_easy_init();



        if (!curl)
            throw std::runtime_error("Failed to create CURL handle");

        std::string response;

        std::string url = "http://localhost" + endpoint;

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

        curl_easy_setopt(
            curl,
            CURLOPT_UNIX_SOCKET_PATH,
            SocketPath.c_str()
        );

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());

        struct curl_slist* headers = nullptr;

        headers = curl_slist_append(
            headers,
            "Content-Type: application/json"
        );

        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        if (!body.empty()) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());

            curl_easy_setopt(
                curl,
                CURLOPT_POSTFIELDSIZE,
                static_cast<long>(body.size())
            );
        }

        CURLcode res = curl_easy_perform(curl);

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        if (res != CURLE_OK) {
            throw std::runtime_error(std::string("Curl error: ") + curl_easy_strerror(res));
        }
        return response;



}

size_t DockerManager::WriteCallback(char *contents, size_t size, size_t nmemb, void *userData)
{
    size_t totalSize = size * nmemb;

    auto* response = static_cast<std::string*>(userData);
    response->append(contents , totalSize);

    return totalSize;
}

void DockerManager::PerformAction(actions action)
{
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
        case stats:
            GetStats();
            break;
    }
}

DockerManager::DockerManager()
{
}

DockerManager::~DockerManager()
{
    Request("DELETE", "/v1.51/containers/bebot-companion-robot?force=true", "");

}
