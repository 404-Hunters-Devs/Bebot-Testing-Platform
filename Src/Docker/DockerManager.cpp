#include "DockerManager.h"
#include "HttpException.h"
#include <memory>
#include <cstdlib>
#include <stdexcept>
#include <cstring>

void DockerManager::BuildWorker(){
    currentStat = Building;
    json result;
    try {
        std::string response = Request("POST" , "/v1.51/build?remote=https%3A%2F%2Fgithub.com%2Fyoboyali%2FBebot-Testing-Platform.git%23main%3ASrc%2FDocker&t=bebot-companion-robot:latest","");
        if (response.empty()) {
            std::cerr << "Error: Empty response from Docker daemon." << std::endl;
            currentStat = BuildFailed;
            return;
        }

        try {
            result = json::parse(response);
        } catch (const json::parse_error& e) {
            std::cerr << "JSON Parse Error: " << e.what() << "\nRaw response: " << response << std::endl;
            currentStat = BuildFailed;
        }
    } catch (const std::exception& e) {
        std::cerr << "BuildWorker exception: " << e.what() << std::endl;
        currentStat = BuildFailed;
    }
}

void DockerManager::BuildContainer()
{   
    if (currentStat == Building){
        return;
    }

    worker = std::jthread(&DockerManager::BuildWorker , this);
}
float DockerManager::GetBuildProgress(){

    if(x == 1.0 || x > 1.0){x = 1.0;}
    return x+=0.001;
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
        }
        catch (const json::parse_error& e)
        {
            std::cerr << e.what() << '\n';
        }
    }
}

std::string DockerManager::Request(const std::string &method, const std::string &endpoint, const std::string &body)
{
    // Determine socket path
    const char* envPath = std::getenv("DOCKER_SOCKET_PATH");
    //std::string socketPath = (envPath && *envPath) ? envPath : "/var/run/docker.sock";
    std::string socketPath = "/Users/alihamdy/.colima/default/docker.sock";
    // Helper to check curl_setopt results
    auto check_setopt = [](CURLcode rc, const char* msg) {
        if (rc != CURLE_OK) {
            throw std::runtime_error(std::string(msg) + ": " + curl_easy_strerror(rc));
        }
    };

    // Create CURL handle with unique_ptr
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    if (!curl) {
        throw std::runtime_error("Failed to create CURL handle");
    }

    // Create header list with unique_ptr
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(nullptr, &curl_slist_free_all);
    headers.reset(curl_slist_append(nullptr, "Content-Type: application/json"));
    if (!headers) {
        throw std::runtime_error("Failed to create CURL header list");
    }

    std::string response;
    std::string url = "http://localhost" + endpoint;

    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str()), "CURLOPT_URL");
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_UNIX_SOCKET_PATH, socketPath.c_str()), "CURLOPT_UNIX_SOCKET_PATH");
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, WriteCallback), "CURLOPT_WRITEFUNCTION");
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response), "CURLOPT_WRITEDATA");
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_CUSTOMREQUEST, method.c_str()), "CURLOPT_CUSTOMREQUEST");
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers.get()), "CURLOPT_HTTPHEADER");

    // Always set 10s connect timeout
    check_setopt(curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT_MS, 10000L), "CURLOPT_CONNECTTIMEOUT_MS");

    // Set overall timeout unless building
    if (endpoint.rfind("/v1.51/build", 0) != 0) {
        check_setopt(curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT_MS, 30000L), "CURLOPT_TIMEOUT_MS");
    }

    if (!body.empty()) {
        check_setopt(curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, body.c_str()), "CURLOPT_POSTFIELDS");
        check_setopt(curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size())), "CURLOPT_POSTFIELDSIZE");
    }

    CURLcode res = curl_easy_perform(curl.get());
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

size_t DockerManager::WriteCallback(char *contents, size_t size, size_t nmemb, void *userData)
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
            case stats:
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
    try {
        Request("DELETE", "/v1.51/containers/bebot-companion-robot?force=true", "");
    } catch (const std::exception& e) {
        std::cerr << "Destructor exception: " << e.what() << std::endl;
    }
}
