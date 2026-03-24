#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <atomic>
#include <string>
#include <uwebsockets/App.h>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>

#include "WordleSolver.h"
#include "WordListLoader.h"

using json = nlohmann::json;

// --- GLOBAL STATE ---
struct PerSocketData {};
uWS::Loop* webLoop = nullptr;
uWS::App* webApp = nullptr;

// Thread-safe flags and solver memory
std::atomic<bool> isScanning{false};
std::mutex solverMutex;
WordleSolverState currentState;
std::string currentGuessStr;

// ---------------------------------------------------------
// THE UI HTML (Custom Delimiter "html" to prevent parser bugs)
// ---------------------------------------------------------
const std::string DASHBOARD_HTML = R"html(
<!DOCTYPE html>
<html>
<head>
    <title>Pi Vision Engine</title>
    <style>
        body { font-family: monospace; background: #121213; color: white; text-align: center; padding: 20px; }
        .guess { font-size: 48px; font-weight: bold; text-transform: uppercase; letter-spacing: 10px; color: #538d4e; margin-top: 20px;}
        .stats { color: #818384; margin-top: 10px; }
        #cameraFeed { max-width: 640px; width: 100%; min-height: 240px; border: 3px solid #3a3a3c; border-radius: 10px; background: #000; display: block; margin: 0 auto;}
        #diag { color: #b59f3b; margin-top: 10px; font-size: 12px;}
        .btn { padding: 15px 30px; font-size: 18px; font-weight: bold; background: #538d4e; color: white; border: none; border-radius: 5px; cursor: pointer; margin-top: 20px; text-transform: uppercase; transition: 0.2s;}
        .btn:hover { background: #43703e; }
        .btn.active { background: #b59f3b; }
    </style>
</head>
<body>
    <h2>🤖 PI-ZERO VISION ENGINE 🤖</h2>

    <img id="cameraFeed" alt="Awaiting Camera Feed..." />
    <div id="diag">Camera Status: Waiting for connection...</div>

    <button id="scanBtn" class="btn" onclick="toggleScan()">Turn Scanner On</button>

    <div id="status" style="margin-top: 20px; color: #538d4e;">UI Booted.</div>
    <div class="guess" id="guess">-----</div>
    <div class="stats" id="stats">Remaining Words: ...</div>

    <script>
        let dataWs = null;
        let isScanning = false;

        function toggleScan() {
            if(dataWs && dataWs.readyState === WebSocket.OPEN) {
                isScanning = !isScanning;
                dataWs.send(JSON.stringify({command: "toggle_scan"}));

                const btn = document.getElementById('scanBtn');
                btn.innerText = isScanning ? "Turn Scanner Off" : "Turn Scanner On";
                btn.className = isScanning ? "btn active" : "btn";
            }
        }

        function connectData() {
            dataWs = new WebSocket('ws://' + location.host + '/stream');
            dataWs.onmessage = (event) => {
                const data = JSON.parse(event.data);
                if(data.status) document.getElementById('status').innerText = data.status;
                if(data.guess) document.getElementById('guess').innerText = data.guess;
                if(data.remaining) document.getElementById('stats').innerText = "Remaining Words: " + data.remaining;

                // Reset button state if the server finished a scan
                if(data.status === "Scan Complete! Enter next guess." || data.status === "WINNER!") {
                    isScanning = false;
                    const btn = document.getElementById('scanBtn');
                    btn.innerText = "Turn Scanner On";
                    btn.className = "btn";
                }
            };
            dataWs.onclose = () => {
                document.getElementById('status').innerText = "❌ Data Disconnected. Retrying...";
                setTimeout(connectData, 1000);
            };
        }

        function connectCamera() {
            const camWs = new WebSocket('ws://' + location.host + '/camera');
            camWs.binaryType = 'blob';
            let lastUrl;

            camWs.onmessage = (event) => {
                document.getElementById('diag').innerText = "Receiving Video | Frame Size: " + event.data.size + " bytes";
                if (lastUrl) URL.revokeObjectURL(lastUrl);
                lastUrl = URL.createObjectURL(event.data);
                document.getElementById('cameraFeed').src = lastUrl;
            };

            camWs.onclose = () => {
                document.getElementById('diag').innerText = "❌ Camera Stream Dropped. Retrying...";
                setTimeout(connectCamera, 1000);
            };
        }

        connectData();
        connectCamera();
    </script>
</body>
</html>
)html";

// ---------------------------------------------------------
// THREAD 2: THE OPENCV & SOLVER LOOP
// ---------------------------------------------------------
void visionLoop() {
    std::cout << "[VISION] Booting V4L2 Hardware Pipeline..." << std::endl;

    cv::VideoCapture cap(0, cv::CAP_V4L2);
    cap.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
    cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
    cap.set(cv::CAP_PROP_FPS, 15);

    if (!cap.isOpened()) {
        std::cerr << "[FATAL] V4L2 Camera failed to open!" << std::endl;
        return;
    }

    // --- DEFINE THE TARGETING RETICLE ---
    int boxSize = 60;
    int spacing = 15;
    int startX = (640 - (5 * boxSize + 4 * spacing)) / 2;
    int startY = (480 - boxSize) / 2;

    std::vector<cv::Rect> reticles;
    for(int i = 0; i < 5; i++) {
        reticles.push_back(cv::Rect(startX + i * (boxSize + spacing), startY, boxSize, boxSize));
    }

    std::vector<uchar> jpegBuffer;
    cv::Mat frame, hsvFrame, greenMask, yellowMask;

    while (true) {
        try {
            cap >> frame;
        } catch (const cv::Exception& e) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        if (frame.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // Draw white guide boxes
        for(const auto& r : reticles) {
            cv::rectangle(frame, r, cv::Scalar(255, 255, 255), 2);
        }

        // --- EXECUTE THE SCAN ---
        if (isScanning.exchange(false)) {
            std::cout << "[VISION] Processing Reticle Data..." << std::endl;

            cv::cvtColor(frame, hsvFrame, cv::COLOR_BGR2HSV);

            // WIDENED THRESHOLDS for screen glare
            cv::inRange(hsvFrame, cv::Scalar(35, 30, 30), cv::Scalar(85, 255, 255), greenMask);
            cv::inRange(hsvFrame, cv::Scalar(10, 30, 30), cv::Scalar(40, 255, 255), yellowMask);

            std::string resultState = "";
            uint8_t feedbackCode = 0;
            constexpr std::array<uint8_t, 5> powersOfThree = {1, 3, 9, 27, 81};

            for(int i = 0; i < 5; i++) {
                int centerX = reticles[i].x + (reticles[i].width / 2);
                int centerY = reticles[i].y + (reticles[i].height / 2);

                if (greenMask.at<uchar>(centerY, centerX) > 0) {
                    resultState += "G";
                    feedbackCode += 2 * powersOfThree[i]; // Correct = 2
                    cv::putText(frame, "G", cv::Point(centerX - 10, centerY + 10), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 3);
                } else if (yellowMask.at<uchar>(centerY, centerX) > 0) {
                    resultState += "Y";
                    feedbackCode += 1 * powersOfThree[i]; // Present = 1
                    cv::putText(frame, "Y", cv::Point(centerX - 10, centerY + 10), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 255), 3);
                } else {
                    resultState += "X"; // Absent = 0
                    cv::putText(frame, "X", cv::Point(centerX - 10, centerY + 10), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(150, 150, 150), 3);
                }
            }

            std::cout << "[VISION] Extracted State: " << resultState << std::endl;

            // --- API INTEGRATION ---
            json updatePayload;
            {
                std::lock_guard<std::mutex> lock(solverMutex);

                // Feed it to the solver!
                currentState = WordleSolver::makeGuess(currentState, feedbackCode);

                // Assuming 'wordList' is globally accessible from WordListLoader.h
                currentGuessStr = wordList[currentState.guessIndex];

                updatePayload["status"] = "Scan Complete! Enter next guess.";
                updatePayload["guess"] = currentGuessStr;
                updatePayload["remaining"] = currentState.possibleWords.size();

                if (resultState == "GGGGG") {
                    updatePayload["status"] = "WINNER!";
                }
            }

            // Broadcast the new optimal guess to the dashboard
            if (webLoop && webApp) {
                webLoop->defer([payload = updatePayload.dump()]() {
                    webApp->publish("data_stream", payload, uWS::OpCode::TEXT);
                });
            }
        }

        cv::resize(frame, frame, cv::Size(320, 240));
        cv::imencode(".jpg", frame, jpegBuffer, {cv::IMWRITE_JPEG_QUALITY, 30});

        if (jpegBuffer.empty()) continue;

        std::string payload(jpegBuffer.begin(), jpegBuffer.end());

        if (webLoop && webApp) {
            webLoop->defer([payload = std::move(payload)]() {
                webApp->publish("camera_stream", payload, uWS::OpCode::BINARY);
            });
        }
    }
}

// ---------------------------------------------------------
// THREAD 1: THE WEB SERVER
// ---------------------------------------------------------
int main() {
    std::cout << "[SYSTEM] Initializing Wordle Solver Engine..." << std::endl;

    // Run the very first entropy pass to get the starting word
    currentState = WordleSolver::makeGuess();
    currentGuessStr = wordList[currentState.guessIndex];

    std::thread cameraThread(visionLoop);
    cameraThread.detach();

    uWS::App app;
    webApp = &app;

    app.get("/", [](auto *res, auto *req) {
        res->writeHeader("Content-Type", "text/html")->end(DASHBOARD_HTML);
    })

    .ws<PerSocketData>("/stream", {
        .idleTimeout = 0,
        .open = [](auto *ws) {
            ws->subscribe("data_stream");
            std::cout << "[WEB] Data Connected." << std::endl;

            // SYNC UI ON CONNECT
            try {
                json initialState;
                initialState["status"] = "Awaiting Camera Scan...";
                {
                    std::lock_guard<std::mutex> lock(solverMutex);
                    initialState["guess"] = currentGuessStr;
                    initialState["remaining"] = currentState.possibleWords.size();
                }
                ws->send(initialState.dump(), uWS::OpCode::TEXT);
            } catch (...) {
                std::cerr << "[WEB] Failed to send initial state." << std::endl;
            }
        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {
            try {
                auto payload = json::parse(message);
                if (payload.value("command", "") == "toggle_scan") {
                    isScanning = !isScanning;
                    std::cout << "[SYSTEM] Scanner Requested." << std::endl;
                }
            } catch (...) {}
        },
        .close = [](auto *ws, int code, std::string_view message) {
            std::cout << "[WEB] Data Disconnected. Code: " << code << std::endl;
        }
    })

    .ws<PerSocketData>("/camera", {
        .compression = uWS::DISABLED,
        .maxPayloadLength = 16 * 1024 * 1024,
        .idleTimeout = 0,
        .maxBackpressure = 16 * 1024 * 1024,
        .open = [](auto *ws) {
            ws->subscribe("camera_stream");
            std::cout << "[WEB] Camera Feed Connected." << std::endl;
        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {},
        .close = [](auto *ws, int code, std::string_view message) {
            std::cout << "[WEB] Camera Feed Disconnected. Code: " << code << std::endl;
        }
    })

    .listen(9001, [](auto *listen_socket) {
        if (listen_socket) {
            webLoop = uWS::Loop::get();
            std::cout << "[SYSTEM] Dashboard live at http://localhost:9001" << std::endl;
        }
    }).run();

    return 0;
}