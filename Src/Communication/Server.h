#ifndef SERVER_H
#define SERVER_H
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdint>
#include <string>
#include <string_view>
#include <arpa/inet.h>
#include <optional>

class Server{

    int serverSocket;
    int clientSocket;
    sockaddr_in serverAddress;
public:
    Server(){
        serverSocket = socket(AF_INET , SOCK_STREAM , 0);
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = htons(6767);
        serverAddress.sin_addr.s_addr = INADDR_ANY;

        if(serverSocket < 0){perror("Socket");}

        if(bind(serverSocket , (struct sockaddr*)&serverAddress ,
             sizeof(serverAddress)) < 0){perror("bind");}
        
        
        if(listen(serverSocket , 5) < 0){perror("listen");}

        clientSocket = accept(serverSocket , nullptr , nullptr);
        
        if(clientSocket < 0){perror("accept");}
        
    }
    ~Server(){close(clientSocket);close(serverSocket);}

    

    bool SendMsg(std::string_view msg){
        
        uint32_t Bytes = static_cast<uint32_t>(msg.size());
        uint32_t header = htonl(Bytes);


        if(!Sendall( reinterpret_cast<const std::byte*>(&header) , 4)){return false;};
        if(!Sendall(reinterpret_cast<const std::byte*>(msg.data()) , msg.size())){return false;}

        return true;
        
    }

    std::optional<std::string> ReadMsg(){
        uint32_t header;
        const uint32_t Max = 1024;
        std::string recieved;
        if(!ReadAll(reinterpret_cast<std::byte*>(&header) , 4)){return std::nullopt;}
        const uint32_t len = ntohl(header);
        if(len > Max){
            return std::nullopt;
        }
        recieved.resize(len);
        if(!ReadAll(reinterpret_cast<std::byte*>(recieved.data()) , len)){return std::nullopt;}

        return recieved;
    }
private:
    bool Sendall(const std::byte* src , size_t size){

        for(size_t i = 0 ; i < size; ){
        ssize_t r = send(clientSocket , src + i , size - i , 0);
        if(r <=0) return false;
        i+=r;
        
    }
    return true;
}
    bool ReadAll(std::byte* dst , size_t size){

        for(size_t i = 0 ; i < size; ){
        ssize_t r = recv(clientSocket , dst + i , size - i , 0);
        if(r <=0) return false;
        i+=r;
        }
    return true;
    }

};

#endif 