#pragma once

#include <stdbool.h>

namespace esperdu {

class WifiSyncServer {
public:
    bool start();
    void stop();
    void handleClient();
    bool isRunning() const { return running_; }

private:
    void registerRoutes();
    bool running_ = false;
};

extern WifiSyncServer g_wifi_sync;

} // namespace esperdu
