#ifndef WORDLESOLVER_BLEDONGLECLIENT_H
#define WORDLESOLVER_BLEDONGLECLIENT_H

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include <simpleble/SimpleBLE.h>

class BleDongleClient {
public:
    using WarningCallback = std::function<void(const std::string &)>;

    explicit BleDongleClient(WarningCallback warningCallback = nullptr);
    ~BleDongleClient();

    void start();
    void stop();

    // Queue a guess for BLE delivery as "guess\n" (LF only).
    void enqueueGuess(const std::string &guess);

private:
    void workerLoop();
    void tryFlushQueue();
    bool ensureConnected();
    void emitWarning(const std::string &message);

    static constexpr const char *kServiceUuid = "0000abcd-0000-1000-8000-00805f9b34fb";
    static constexpr const char *kCharacteristicUuid = "00001234-0000-1000-8000-00805f9b34fb";

    WarningCallback warningCallback;

    std::atomic<bool> running{false};
    std::thread worker;

    std::mutex queueMutex;
    std::deque<std::string> pendingMessages;

    std::mutex bleMutex;
    SimpleBLE::Adapter adapter;
    SimpleBLE::Peripheral peripheral;
    bool connected = false;
    std::string resolvedServiceUuid = kServiceUuid;
    std::string resolvedCharacteristicUuid = kCharacteristicUuid;
    std::chrono::steady_clock::time_point lastConnectAttempt{};
};

#endif // WORDLESOLVER_BLEDONGLECLIENT_H

