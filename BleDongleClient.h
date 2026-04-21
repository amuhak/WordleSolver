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

    static constexpr const char *kPeripheralName = "WordleDongle";
    static constexpr const char *kServiceUuid = "ABCD";
    static constexpr const char *kCharacteristicUuid = "1234";

    WarningCallback warningCallback_;

    std::atomic<bool> running_{false};
    std::thread worker_;

    std::mutex queueMutex_;
    std::deque<std::string> pendingMessages_;

    std::mutex bleMutex_;
    SimpleBLE::Adapter adapter_;
    SimpleBLE::Peripheral peripheral_;
    bool connected_ = false;
    std::string resolvedServiceUuid_ = kServiceUuid;
    std::string resolvedCharacteristicUuid_ = kCharacteristicUuid;
    std::chrono::steady_clock::time_point lastConnectAttempt_{};
};

#endif // WORDLESOLVER_BLEDONGLECLIENT_H

