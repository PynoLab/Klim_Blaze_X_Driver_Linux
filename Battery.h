#pragma once

#include <fstream>
#include <string>

class Battery
{
public:
    int getBatteryLevel() const
    {
        return readValue("/sys/class/power_supply/BAT0/capacity");
    }

    int getBatteryPlugged() const
    {
        return readValue("/sys/class/power_supply/AC/online");
    }

private:
    static int readValue(const char *path)
    {
        std::ifstream file(path);
        int value;
        return file >> value ? value : -1;
    }
};