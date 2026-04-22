#include "BleDongleClient.h"

#include <iostream>
#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

BleDongleClient::BleDongleClient(WarningCallback warningCallbackFn) : warningCallback(std::move(warningCallbackFn)) {}

BleDongleClient::~BleDongleClient() {
    stop();
}

void BleDongleClient::start() {
    if (running.exchange(true)) {
        return;
    }
    worker = std::thread(&BleDongleClient::workerLoop, this);
}

void BleDongleClient::stop() {
    if (!running.exchange(false)) {
        return;
    }

    if (worker.joinable()) {
        worker.join();
    }

    std::lock_guard<std::mutex> lock(bleMutex);
    if (peripheral.initialized() && peripheral.is_connected()) {
        try { peripheral.disconnect(); } catch(...) {}
    }
    connected = false;
    resolvedServiceUuid = kServiceUuid;
    resolvedCharacteristicUuid = kCharacteristicUuid;
}

void BleDongleClient::enqueueGuess(const std::string &guess) {
    if (guess.empty()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(queueMutex);
        pendingMessages.push_back(guess + "\n");
    }

    tryFlushQueue();
}

void BleDongleClient::workerLoop() {
    while (running.load()) {
        tryFlushQueue();
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void BleDongleClient::tryFlushQueue() {
    {
        std::lock_guard<std::mutex> queueLock(queueMutex);
        if (pendingMessages.empty()) {
            return;
        }
    }

    if (!ensureConnected()) {
        return;
    }

    while (running.load()) {
        std::string message;
        {
            std::lock_guard<std::mutex> queueLock(queueMutex);
            if (pendingMessages.empty()) {
                break;
            }
            message = pendingMessages.front();
        }

        try {
            {
                std::lock_guard<std::mutex> bleLock(bleMutex);
                peripheral.write_command(resolvedServiceUuid,
                                          resolvedCharacteristicUuid,
                                          SimpleBLE::ByteArray(message));
            }

            std::lock_guard<std::mutex> queueLock(queueMutex);
            pendingMessages.pop_front();
        } catch (...) {
            {
                std::lock_guard<std::mutex> bleLock(bleMutex);
                connected = false;
            }
            emitWarning("BLE send failed, queued for retry.");
            break;
        }
    }
}

bool BleDongleClient::ensureConnected() {
    {
        std::lock_guard<std::mutex> bleLock(bleMutex);
        if (connected && peripheral.initialized()) {
            try {
                if (peripheral.is_connected()) {
                    return true;
                }
            } catch (...) {}
            connected = false;
        }

        const auto now = std::chrono::steady_clock::now();
        if (lastConnectAttempt.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - lastConnectAttempt).count() < 1000) {
            return false;
        }
        lastConnectAttempt = now;
    }

    try {
        std::lock_guard<std::mutex> bleLock(bleMutex);

        if (!adapter.initialized()) {
            auto adapters = SimpleBLE::Adapter::get_adapters();
            if (adapters.empty()) return false;
            adapter = adapters.front();
        }

        const char *preferredAddress = std::getenv("WORDLE_DONGLE_MAC");
        if (!preferredAddress || std::string(preferredAddress).empty()) return false;
        std::string targetAddress = preferredAddress;

        adapter.scan_for(1500);
        for (auto &candidate: adapter.scan_get_results()) {
            if (candidate.address() == targetAddress) {
                peripheral = candidate;
                break;
            }
        }

        if (!peripheral.initialized()) return false;

        peripheral.connect();
        if (!peripheral.is_connected()) return false;

        peripheral.set_callback_on_disconnected([this]() {
            std::lock_guard<std::mutex> lock(bleMutex);
            connected = false;
        });

        connected = true;
        std::cout << "[BLE] Connected to dongle by MAC address." << std::endl;
        return true;

    } catch (...) {
        return false;
    }
}

void BleDongleClient::emitWarning(const std::string &message) {
    std::cerr << "[BLE] " << message << std::endl;
    if (warningCallback) {
        warningCallback(message);
    }
}
