#include <algorithm>
#include <array>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <syslog.h>
#include <unistd.h>

#include "Battery.h"
#include "KlimBlazeX.h"

namespace
{
    constexpr uint16_t VENDOR_ID = 0x260d;
    constexpr std::array<uint16_t, 2> PRODUCT_IDS = {0x1113, 0x0000};
    constexpr unsigned DELAY_SEC = 5;
    constexpr int LOW_BATTERY = 20;
    constexpr int LEVEL_STEP = 3;

    enum class Mode
    {
        None,
        Error,
        Charging,
        Level
    };

    volatile std::sig_atomic_t running = 1;

    void stop(int) { running = 0; }

    void logMessage(int priority, const std::string &message)
    {
        syslog(priority, "%s", message.c_str());
    }

    bool connect(KlimBlazeX &mouse)
    {
        for (uint16_t productId : PRODUCT_IDS)
        {
            if (mouse.bind(VENDOR_ID, productId))
            {
                mouse.set20MinInactivity();
                return true;
            }
        }
        return false;
    }

    bool showLevel(KlimBlazeX &mouse, int level)
    {
        if (level <= LOW_BATTERY)
            return mouse.setColor(255, 0, 0);

        const int hue = std::min(level, 100) * 120 / 100;
        const auto red = static_cast<uint8_t>(std::min(255, (120 - hue) * 255 / 60));
        const auto green = static_cast<uint8_t>(std::min(255, hue * 255 / 60));
        return mouse.setColor(red, green, 0);
    }
}

int main()
{
    openlog("KlimBlazeX", LOG_PID | LOG_PERROR, LOG_DAEMON);

    if (geteuid() != 0)
    {
        logMessage(LOG_ERR, "You need to be root");
        return EXIT_FAILURE;
    }

    if (daemon(0, 0) != 0)
    {
        logMessage(LOG_ERR, "Unable to start daemon");
        return EXIT_FAILURE;
    }

    std::signal(SIGTERM, stop);
    std::signal(SIGINT, stop);
    std::signal(SIGHUP, SIG_IGN);
    logMessage(LOG_INFO, "Daemon started");

    KlimBlazeX mouse;
    Battery battery;
    Mode mode = Mode::None;
    int shownLevel = 0;
    bool connected = false;

    while (running)
    {
        if (!mouse.isBind())
        {
            if (connected)
                logMessage(LOG_ERR, "Mouse disconnected");

            connected = connect(mouse);
            mode = Mode::None;

            if (!connected)
            {
                sleep(DELAY_SEC);
                continue;
            }
            logMessage(LOG_INFO, "Mouse connected");
        }

        const int level = battery.getBatteryLevel();
        const int plugged = battery.getBatteryPlugged();

        if (level < 0 || plugged < 0)
        {
            if (mode != Mode::Error)
            {
                logMessage(LOG_ERR, "Unable to read battery level or AC file");
                if (mouse.setColor(255, 255, 255))
                    mode = Mode::Error;
            }
        }
        else if (plugged > 0)
        {
            if (mode != Mode::Charging && mouse.setStream())
                mode = Mode::Charging;
        }
        else if (mode != Mode::Level || std::abs(shownLevel - level) > LEVEL_STEP)
        {
            if (showLevel(mouse, level))
            {
                mode = Mode::Level;
                shownLevel = level;
            }
        }

        sleep(DELAY_SEC);
    }

    logMessage(LOG_INFO, "Daemon stopped");
    closelog();
    return EXIT_SUCCESS;
}