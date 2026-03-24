#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <uwebsockets/App.h>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>

#include "WordleSolver.h"
#include "WordListLoader.h"

using json = nlohmann::json;

static std::string fourccToString(int fourcc) {
    return {
        static_cast<char>(fourcc & 0xFF),
        static_cast<char>((fourcc >> 8) & 0xFF),
        static_cast<char>((fourcc >> 16) & 0xFF),
        static_cast<char>((fourcc >> 24) & 0xFF)
    };
}

struct PerSocketData {};
uWS::Loop* webLoop = nullptr;
uWS::App* webApp = nullptr;

// ---------------------------------------------------------
// THE UI HTML (Upgraded with Auto-Reconnect & Diagnostics)
// ---------------------------------------------------------
const std::string DASHBOARD_HTML = R"(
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
    </style>
</head>
<body>
    <h2>🤖 PI-ZERO VISION ENGINE 🤖</h2>

    <img id="cameraFeed" alt="Awaiting Camera Feed..." />
    <div id="diag">Camera Status: Waiting for connection...</div>

    <div id="status" style="margin-top: 20px; color: #538d4e;">UI Booted.</div>
    <div class="guess" id="guess">-----</div>
    <div class="stats" id="stats">Remaining Words: 14855</div>

    <script>
        function connectData() {
            const dataWs = new WebSocket('ws://' + location.host + '/stream');
            dataWs.onmessage = (event) => {
                const data = JSON.parse(event.data);
                if(data.status) document.getElementById('status').innerText = data.status;
                if(data.guess) document.getElementById('guess').innerText = data.guess;
                if(data.remaining) document.getElementById('stats').innerText = "Remaining Words: " + data.remaining;
            };
            dataWs.onclose = () => {
                document.getElementById('status').innerText = "❌ Data Disconnected. Retrying...";
                setTimeout(connectData, 1000); // Auto Reconnect
            };
        }

        function connectCamera() {
            const camWs = new WebSocket('ws://' + location.host + '/camera');
            camWs.binaryType = 'blob';
            let lastUrl;

            camWs.onmessage = (event) => {
                // Update diagnostic text so we know bytes are actually arriving
                document.getElementById('diag').innerText = "Receiving Video | Frame Size: " + event.data.size + " bytes";

                if (lastUrl) URL.revokeObjectURL(lastUrl);
                lastUrl = URL.createObjectURL(event.data);
                document.getElementById('cameraFeed').src = lastUrl;
            };

            camWs.onclose = () => {
                document.getElementById('diag').innerText = "❌ Camera Stream Dropped. Retrying...";
                setTimeout(connectCamera, 1000); // Auto Reconnect
            };
        }

        // Boot the connections
        connectData();
        connectCamera();
    </script>
</body>
</html>
)";

// ---------------------------------------------------------
// THREAD 2: THE OPENCV & SOLVER LOOP
// ---------------------------------------------------------
void visionLoop() {
    std::cout << "[VISION] Booting V4L2 Hardware Pipeline..." << std::endl;

    cv::VideoCapture cap(0, cv::CAP_V4L2);

    // 1. Force MJPEG so OpenCV and libcamerify agree on the memory format
    cap.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
    cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
    cap.set(cv::CAP_PROP_FPS, 15);

    if (!cap.isOpened()) {
        std::cerr << "[FATAL] V4L2 Camera failed to open!" << std::endl;
        return;
    }

    std::vector<uchar> jpegBuffer;
    cv::Mat frame;

    while (true) {
        // 2. Armor-plate the frame grab against hardware warmup corruption
        try {
            cap >> frame;
        } catch (const cv::Exception& e) {
            std::cerr << "[WARN] Dropping malformed hardware frame..." << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        if (frame.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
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
    }}

// ---------------------------------------------------------
// THREAD 1: THE WEB SERVER
// ---------------------------------------------------------
int main() {
    std::cout << "[SYSTEM] Initializing 220MB Cache..." << std::endl;
    WordleSolver::makeGuess(std::nullopt, std::nullopt);

    std::thread cameraThread(visionLoop);
    cameraThread.detach();

    uWS::App app;
    webApp = &app;

    app.get("/", [](auto *res, auto *req) {
        res->writeHeader("Content-Type", "text/html")->end(DASHBOARD_HTML);
    })

    // VITAL FIX: .idleTimeout = 0 disables server-side dropping.
    .ws<PerSocketData>("/stream", {
        .idleTimeout = 0,
        .open = [](auto *ws) {
            ws->subscribe("data_stream");
            std::cout << "[WEB] Data Connected." << std::endl;
        },
        .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {},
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