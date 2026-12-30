#ifndef HTTPEXCEPTION_H
#define HTTPEXCEPTION_H

#include <stdexcept>
#include <string>

class HttpException : public std::runtime_error {
    int statusCode;
public:
    HttpException(int status, const std::string& message)
        : std::runtime_error(message), statusCode(status) {}

    int getStatus() const { return statusCode; }
};

#endif // HTTPEXCEPTION_H
