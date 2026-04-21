#include "BleDongleClient.h"

#include <iostream>
#include <cctype>
#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

constexpr const char *kBluetoothBaseSuffix = "00001000800000805f9b34fb";

std::string normalizeUuid(std::string uuid) {
    uuid.erase(std::remove_if(uuid.begin(), uuid.end(), [](unsigned char c) {
        return c == '-';
    }), uuid.end());
    std::transform(uuid.begin(), uuid.end(), uuid.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return uuid;
}

std::string canonicalizeUuid(const std::string &uuid) {
    std::string normalized = normalizeUuid(uuid);
    if (normalized.size() == 4) {
        return "0000" + normalized + kBluetoothBaseSuffix;
    }
    if (normalized.size() == 8) {
        return normalized + kBluetoothBaseSuffix;
    }
    return normalized;
}

bool uuidMatches(const std::string &observed, const std::string &target) {
    return canonicalizeUuid(observed) == canonicalizeUuid(target);
}

std::string normalizeAddress(std::string address) {
    address.erase(std::remove_if(address.begin(), address.end(), [](unsigned char c) {
        return c == ':' || c == '-';
    }), address.end());
    std::transform(address.begin(), address.end(), address.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return address;
}

bool hasServiceUuid(SimpleBLE::Peripheral &candidate, const std::string &targetUuid) {
    try {
        for (auto &service: candidate.services()) {
            if (uuidMatches(service.uuid(), targetUuid)) {
                return true;
            }
        }
    } catch (...) {
    }
    return false;
}

bool disconnectQuietly(SimpleBLE::Peripheral &candidate) {
    try {
        if (candidate.initialized() && candidate.is_connected()) {
            candidate.disconnect();
            return true;
        }
    } catch (...) {
    }
    return false;
}

bool resolveGattUuids(SimpleBLE::Peripheral &candidate,
                      const std::string       &targetServiceUuid,
                      const std::string       &targetCharacteristicUuid,
                      std::string             &resolvedServiceUuid,
                      std::string             &resolvedCharacteristicUuid) {
    try {
        for (auto &service: candidate.services()) {
            if (!uuidMatches(service.uuid(), targetServiceUuid)) {
                continue;
            }

            const std::string serviceUuid = service.uuid();
            for (auto &characteristic: service.characteristics()) {
                if (uuidMatches(characteristic.uuid(), targetCharacteristicUuid)) {
                    resolvedServiceUuid = serviceUuid;
                    resolvedCharacteristicUuid = characteristic.uuid();
                    return true;
                }
            }
        }
    } catch (...) {
    }

    return false;
}

} // namespace

BleDongleClient::BleDongleClient(WarningCallback warningCallback) : warningCallback_(std::move(warningCallback)) {}

BleDongleClient::~BleDongleClient() {
    stop();
}

void BleDongleClient::start() {
    if (running_.exchange(true)) {
        return;
    }
    worker_ = std::thread(&BleDongleClient::workerLoop, this);
}

void BleDongleClient::stop() {
    if (!running_.exchange(false)) {
        return;
    }

    if (worker_.joinable()) {
        worker_.join();
    }

    std::lock_guard<std::mutex> lock(bleMutex_);
    if (peripheral_.initialized()) {
        try {
            if (peripheral_.is_connected()) {
                peripheral_.disconnect();
            }
        } catch (...) {
        }
    }
    connected_ = false;
    resolvedServiceUuid_ = kServiceUuid;
    resolvedCharacteristicUuid_ = kCharacteristicUuid;
}

void BleDongleClient::enqueueGuess(const std::string &guess) {
    if (guess.empty()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        pendingMessages_.push_back(guess + "\n");
    }

    tryFlushQueue();
}

void BleDongleClient::workerLoop() {
    while (running_.load()) {
        tryFlushQueue();
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void BleDongleClient::tryFlushQueue() {
    {
        std::lock_guard<std::mutex> queueLock(queueMutex_);
        if (pendingMessages_.empty()) {
            return;
        }
    }

    if (!ensureConnected()) {
        return;
    }

    while (running_.load()) {
        std::string message;
        {
            std::lock_guard<std::mutex> queueLock(queueMutex_);
            if (pendingMessages_.empty()) {
                break;
            }
            message = pendingMessages_.front();
        }

        try {
            {
                std::lock_guard<std::mutex> bleLock(bleMutex_);
                peripheral_.write_command(resolvedServiceUuid_,
                                          resolvedCharacteristicUuid_,
                                          SimpleBLE::ByteArray(message));
            }

            std::lock_guard<std::mutex> queueLock(queueMutex_);
            pendingMessages_.pop_front();
        } catch (const std::exception &e) {
            {
                std::lock_guard<std::mutex> bleLock(bleMutex_);
                connected_ = false;
            }
            emitWarning(std::string("BLE send failed, queued for retry: ") + e.what());
            break;
        } catch (...) {
            {
                std::lock_guard<std::mutex> bleLock(bleMutex_);
                connected_ = false;
            }
            emitWarning("BLE send failed with unknown error, queued for retry.");
            break;
        }
    }
}

bool BleDongleClient::ensureConnected() {
    {
        std::lock_guard<std::mutex> bleLock(bleMutex_);
        if (connected_ && peripheral_.initialized()) {
            try {
                if (peripheral_.is_connected()) {
                    return true;
                }
            } catch (...) {
            }
            connected_ = false;
        }

        const auto now = std::chrono::steady_clock::now();
        if (lastConnectAttempt_.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - lastConnectAttempt_).count() < 1000) {
            return false;
        }
        lastConnectAttempt_ = now;
    }

    try {
        std::lock_guard<std::mutex> bleLock(bleMutex_);

        if (!adapter_.initialized()) {
            auto adapters = SimpleBLE::Adapter::get_adapters();
            if (adapters.empty()) {
                emitWarning("BLE warning: no adapter found, keeping guesses queued.");
                return false;
            }
            adapter_ = adapters.front();
        }

        if (!adapter_.is_powered()) {
            adapter_.power_on();
        }

        adapter_.scan_for(1500);
        auto peripherals = adapter_.scan_get_results();

        SimpleBLE::Peripheral match;
        bool matchedByAddress = false;
        bool matchedByService = false;
        bool matchedAfterConnectProbe = false;
        const char *preferredAddress = std::getenv("WORDLE_DONGLE_MAC");
        const std::string normalizedPreferredAddress = preferredAddress ? normalizeAddress(preferredAddress) : "";
        for (auto &candidate: peripherals) {
            if (!normalizedPreferredAddress.empty()) {
                try {
                    if (normalizeAddress(candidate.address()) == normalizedPreferredAddress) {
                        match = candidate;
                        matchedByAddress = true;
                        break;
                    }
                } catch (...) {
                }
            }

            if (candidate.identifier() == kPeripheralName) {
                match = candidate;
                break;
            }

            if (!match.initialized() && hasServiceUuid(candidate, kServiceUuid)) {
                match = candidate;
                matchedByService = true;
            }
        }

        // Some devices do not expose their service UUIDs in advertisements.
        // Probe connectable candidates to validate service UUID post-connect.
        if (!match.initialized()) {
            for (auto &candidate: peripherals) {
                try {
                    if (!candidate.is_connectable()) {
                        continue;
                    }

                    candidate.connect();
                    if (!candidate.is_connected()) {
                        continue;
                    }

                    if (hasServiceUuid(candidate, kServiceUuid)) {
                        match = candidate;
                        matchedByService = true;
                        matchedAfterConnectProbe = true;
                        break;
                    }

                    disconnectQuietly(candidate);
                } catch (...) {
                    disconnectQuietly(candidate);
                }
            }
        }

        if (!match.initialized()) {
            emitWarning("BLE warning: WordleDongle not found by name/service UUID, keeping guesses queued.");
            return false;
        }

        match.connect();
        if (!match.is_connected()) {
            emitWarning("BLE warning: failed to connect to WordleDongle, keeping guesses queued.");
            return false;
        }

        std::string resolvedServiceUuid;
        std::string resolvedCharacteristicUuid;
        if (!resolveGattUuids(match,
                              kServiceUuid,
                              kCharacteristicUuid,
                              resolvedServiceUuid,
                              resolvedCharacteristicUuid)) {
            disconnectQuietly(match);
            emitWarning("BLE warning: connected to dongle, but ABCD/1234 service/characteristic not found.");
            return false;
        }

        match.set_callback_on_disconnected([this]() {
            {
                std::lock_guard<std::mutex> lock(bleMutex_);
                connected_ = false;
            }
            emitWarning("BLE warning: dongle disconnected, queued guesses will retry.");
        });

        peripheral_ = match;
        connected_ = true;
        resolvedServiceUuid_ = std::move(resolvedServiceUuid);
        resolvedCharacteristicUuid_ = std::move(resolvedCharacteristicUuid);
        if (matchedByAddress) {
            std::cout << "[BLE] Connected to dongle by MAC address." << std::endl;
        } else if (matchedByService && match.identifier() != kPeripheralName) {
            if (matchedAfterConnectProbe) {
                std::cout << "[BLE] Connected to dongle by service UUID after connect-probe: " << match.identifier()
                          << std::endl;
            } else {
                std::cout << "[BLE] Connected to dongle by service UUID: " << match.identifier() << std::endl;
            }
        } else {
            std::cout << "[BLE] Connected to WordleDongle." << std::endl;
        }
        return true;

    } catch (const std::exception &e) {
        emitWarning(std::string("BLE warning: connect failed, queued for retry: ") + e.what());
    } catch (...) {
        emitWarning("BLE warning: connect failed with unknown error, queued for retry.");
    }

    return false;
}

void BleDongleClient::emitWarning(const std::string &message) {
    std::cerr << "[BLE] " << message << std::endl;
    if (warningCallback_) {
        warningCallback_(message);
    }
}

