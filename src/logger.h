#pragma once
#include <string>
#include <fstream>

class Logger {
public:
    static Logger& get();
    void log(const std::string& msg);
private:
    Logger();
    std::ofstream m_file;
};
