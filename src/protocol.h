#pragma once
#include <string>

constexpr int BUFFER_SIZE = 4096;

enum class CommandType {
    SET,
    GET,
    DEL,
    UNKNOWN
};
