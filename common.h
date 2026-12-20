#pragma once
#include <cerrno>
#include <stdexcept>
#include <string>

class FileError : public std::runtime_error {
public:
    FileError(const std::string& message) : std::runtime_error(message) {}
};

inline std::string openErrorText(const std::string& path) {
    if (errno == ENOENT) return "файл " + path + " не найден";
    if (errno == EACCES || errno == EPERM) return "отказано в доступе к файлу " + path;
    return "не удалось открыть файл " + path;
}

// Пользователь путь не вводит, имена файлов заданы константами (ТЗ 4.4.8)
const char* const FILE_STUDENTS  = "students.bin";
const char* const FILE_TMP       = "students.tmp";
const char* const FILE_STATEMENT = "statement.bin";
const char* const FILE_SIGNATURE = "statement.sig";
const char* const FILE_USERS     = "users.bin";
