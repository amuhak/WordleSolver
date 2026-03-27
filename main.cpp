#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <mutex>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>
#include <string>
#include <thread>
#include <uwebsockets/App.h>
#include <vector>

#include "WordListLoader.h"
#include "WordleSolver.h"

using json = nlohmann::json;

// --- GLOBAL STATE ---
struct PerSocketData {};
uWS::Loop *webLoop = nullptr;
uWS::App  *webApp = nullptr;

// Thread-safe flags and solver memory
std::atomic<bool> isScanning{false};
std::atomic<bool> isAlignmentMode{true};

std::atomic<double> rotationDegVal{0.0};
std::atomic<int>    cropTopVal{0};
std::atomic<int>    cropBottomVal{0};
std::atomic<int>    cropLeftVal{0};
std::atomic<int>    cropRightVal{23};

std::mutex        solverMutex;
WordleSolverState currentState;
std::string       currentGuessStr;
int               currentAttempt = 0;

std::mutex configMutex;

std::string getConfigPath() {
    const char *home = std::getenv("HOME");
    if (home && *home) {
        return std::string(home) + "/.wordleConfig";
    }
    return ".wordleConfig";
}

void saveCalibrationConfig() {
    std::lock_guard<std::mutex> lock(configMutex);

    json cfg;
    cfg["version"] = 1;
    cfg["calibration"] = {
        {"rotate", rotationDegVal.load()},
        {"cropT", cropTopVal.load()},
        {"cropB", cropBottomVal.load()},
        {"cropL", cropLeftVal.load()},
        {"cropR", cropRightVal.load()}
    };

    std::ofstream out(getConfigPath(), std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "[CONFIG] Failed to write ~/.wordleConfig" << std::endl;
        return;
    }
    out << cfg.dump(2);
}

void loadCalibrationConfig() {
    std::lock_guard<std::mutex> lock(configMutex);

    std::ifstream in(getConfigPath());
    if (!in.is_open()) {
        std::cout << "[CONFIG] No ~/.wordleConfig found. Using defaults." << std::endl;
        return;
    }

    try {
        json cfg;
        in >> cfg;
        const json &calibration = cfg.contains("calibration") ? cfg["calibration"] : cfg;

        const double rotate = calibration.value("rotate", rotationDegVal.load());
        const int cropT = std::max(0, calibration.value("cropT", cropTopVal.load()));
        const int cropB = std::max(0, calibration.value("cropB", cropBottomVal.load()));
        const int cropL = std::max(0, calibration.value("cropL", cropLeftVal.load()));
        const int cropR = std::max(0, calibration.value("cropR", cropRightVal.load()));

        rotationDegVal.store(rotate);
        cropTopVal.store(cropT);
        cropBottomVal.store(cropB);
        cropLeftVal.store(cropL);
        cropRightVal.store(cropR);

        std::cout << "[CONFIG] Loaded calibration from ~/.wordleConfig" << std::endl;
    } catch (const std::exception &e) {
        std::cerr << "[CONFIG] Failed to parse ~/.wordleConfig: " << e.what() << std::endl;
    }
}

// ---------------------------------------------------------
// THE UI HTML (Custom Delimiter "html" to prevent parser bugs)
// ---------------------------------------------------------
const std::string DASHBOARD_HTML = R"html(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>Pi Vision Engine</title>
    <link href="https://fonts.googleapis.com/css2?family=Fira+Code:wght@400;700&display=swap" rel="stylesheet">
    <style>
        * { box-sizing: border-box; }
        body {
            font-family: 'Fira Code', monospace;
            background: #090a0f;
            background-image:
                radial-gradient(circle at 15% 50%, rgba(0, 255, 136, 0.05), transparent 25%),
                radial-gradient(circle at 85% 30%, rgba(0, 184, 255, 0.05), transparent 25%);
            color: #d1d5db;
            text-align: center;
            padding: 20px;
            margin: 0;
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            align-items: center;
        }
        h2 {
            font-size: 2.5rem;
            margin-bottom: 20px;
            background: linear-gradient(90deg, #00ff88, #00b8ff);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
            text-shadow: 0 0 30px rgba(0, 255, 136, 0.2);
            text-transform: uppercase;
            letter-spacing: 4px;
        }
        .main-container {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 30px;
            width: 100%;
            max-width: 1400px;
            background: rgba(15, 16, 21, 0.7);
            border: 1px solid rgba(255, 255, 255, 0.05);
            border-radius: 20px;
            padding: 30px;
            box-shadow: 0 20px 50px rgba(0,0,0,0.5);
            backdrop-filter: blur(10px);
        }
        .left-col, .right-col {
            display: flex;
            flex-direction: column;
            align-items: center;
        }
        .header-section {
            grid-column: 1 / -1;
            text-align: center;
        }
        #cameraFeed {
            width: 100%;
            max-width: 720px;
            height: auto;
            object-fit: cover;
            border: 2px solid rgba(0, 255, 136, 0.3);
            border-radius: 12px;
            background: transparent;
            display: block;
            margin: 0 auto;
            box-shadow: 0 0 20px rgba(0, 255, 136, 0.1);
        }
        #diag { color: #8892b0; margin-top: 15px; font-size: 13px; letter-spacing: 1px; }

        .controls {
            display: flex;
            gap: 20px;
            margin-top: 30px;
            flex-wrap: wrap;
            justify-content: center;
        }
        .btn {
            padding: 15px 30px;
            font-size: 16px;
            font-family: inherit;
            font-weight: bold;
            background: linear-gradient(145deg, #1a1c23, #111217);
            color: #8892b0;
            border: 1px solid #2a2d39;
            border-radius: 8px;
            cursor: pointer;
            text-transform: uppercase;
            letter-spacing: 2px;
            transition: all 0.3s ease;
            box-shadow: 0 4px 15px rgba(0,0,0,0.2);
        }
        .btn:hover {
            border-color: #00ff88;
            color: #00ff88;
            box-shadow: 0 0 15px rgba(0, 255, 136, 0.2);
            transform: translateY(-2px);
        }
        .btn.active {
            background: linear-gradient(145deg, rgba(0, 255, 136, 0.1), rgba(0, 184, 255, 0.1));
            border-color: #00ff88;
            color: #00ff88;
            box-shadow: 0 0 20px rgba(0, 255, 136, 0.2);
        }

        .adj-box {
            margin-top: 30px;
            background: rgba(20, 22, 28, 0.8);
            padding: 25px;
            border-radius: 15px;
            border: 1px solid rgba(255,255,255,0.05);
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
            gap: 15px;
            text-align: right;
            box-shadow: inset 0 0 20px rgba(0,0,0,0.5);
            width: 100%;
            max-width: 600px;
        }
        .adj-header {
            grid-column: 1 / -1;
            text-align: center;
            color: #00b8ff;
            font-weight: bold;
            margin-bottom: 5px;
            letter-spacing: 2px;
            text-transform: uppercase;
        }
        .adj-box label {
            display: flex;
            align-items: center;
            justify-content: space-between;
            color: #a0aec0;
            font-size: 14px;
        }
        .adj-box input {
            width: 80px;
            background: #0d0e12;
            color: #00ff88;
            border: 1px solid #2a2d39;
            border-radius: 6px;
            padding: 8px 12px;
            font-family: inherit;
            font-weight: bold;
            text-align: center;
            transition: border-color 0.3s;
        }
        .adj-box input:focus {
            outline: none;
            border-color: #00ff88;
            box-shadow: 0 0 10px rgba(0, 255, 136, 0.2);
        }

        #status { margin-top: 30px; color: #00ff88; font-size: 1.1em; letter-spacing: 1px; }
        .guess {
            font-size: 64px;
            font-weight: bold;
            text-transform: uppercase;
            letter-spacing: 15px;
            color: #fff;
            margin: 20px 0;
            text-shadow: 0 0 20px rgba(0, 255, 136, 0.5), 0 0 40px rgba(0, 184, 255, 0.3);
        }
        .stats { color: #8892b0; margin-top: 10px; font-size: 18px; letter-spacing: 1px;}
        
        .result-box {
            margin-top: 30px;
            padding: 40px;
            background: rgba(20, 22, 28, 0.8);
            border-radius: 15px;
            border: 1px solid rgba(0, 255, 136, 0.2);
            box-shadow: inset 0 0 30px rgba(0, 255, 136, 0.05), 0 10px 30px rgba(0,0,0,0.5);
            width: 100%;
            max-width: 600px;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            flex-grow: 1;
        }

        /* Custom scrollbar for inputs */
        input[type=number]::-webkit-inner-spin-button,
        input[type=number]::-webkit-outer-spin-button {
            opacity: 1;
        }
    </style>
</head>
<body>
    <div class="main-container">
        <div class="header-section">
            <h2>Wordle Solver</h2>
        </div>

        <div class="left-col">
            <img id="cameraFeed" alt="Awaiting Camera Feed..." />
            <div id="diag">Camera Status: Waiting for connection...</div>

            <div class="controls">
                <button id="scanBtn" class="btn" onclick="toggleScan()">Turn Scanner On</button>
                <button id="alignBtn" class="btn active" onclick="toggleAlign()">Alignment Mode: ON</button>
            </div>
        </div>

        <div class="right-col">
            <div class="adj-box">
                <div class="adj-header">Camera Calibration</div>
                <label>Rotate (°): <input type="number" id="rotIn" value="0" step="1" oninput="sendAdjustments()" /></label>
                <label>Crop Top: <input type="number" id="cropTIn" value="0" step="10" oninput="sendAdjustments()" /></label>
                <label>Crop Bottom: <input type="number" id="cropBIn" value="0" step="10" oninput="sendAdjustments()" /></label>
                <label>Crop Left: <input type="number" id="cropLIn" value="0" step="10" oninput="sendAdjustments()" /></label>
                <label>Crop Right: <input type="number" id="cropRIn" value="23" step="10" oninput="sendAdjustments()" /></label>
            </div>

            <div class="result-box">
                <div id="status">UI Booted.</div>
                <div class="guess" id="guess">-----</div>
                <div class="stats" id="stats">Remaining Words: ...</div>
            </div>
        </div>
    </div>

    <script>
        let dataWs = null;
        let isScanning = false;
        let isAlignmentMode = true;
        const wsProtocol = (location.protocol === 'https:') ? 'wss' : 'ws';

        function sendAdjustments() {
            if(dataWs && dataWs.readyState === WebSocket.OPEN) {
                dataWs.send(JSON.stringify({
                    command: "adjust",
                    rotate: parseFloat(document.getElementById('rotIn').value) || 0,
                    cropT: parseInt(document.getElementById('cropTIn').value) || 0,
                    cropB: parseInt(document.getElementById('cropBIn').value) || 0,
                    cropL: parseInt(document.getElementById('cropLIn').value) || 0,
                    cropR: parseInt(document.getElementById('cropRIn').value) || 0
                }));
            }
        }

        function toggleAlign() {
            if(dataWs && dataWs.readyState === WebSocket.OPEN) {
                isAlignmentMode = !isAlignmentMode;
                dataWs.send(JSON.stringify({command: "toggle_align"}));

                const btn = document.getElementById('alignBtn');
                btn.innerText = isAlignmentMode ? "Alignment Mode: ON" : "Alignment Mode: OFF";
                btn.className = isAlignmentMode ? "btn active" : "btn";
            }
        }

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
            dataWs = new WebSocket(wsProtocol + '://' + location.host + '/stream');
            dataWs.onmessage = (event) => {
                const data = JSON.parse(event.data);
                if(data.status) document.getElementById('status').innerText = data.status;
                if(data.guess) document.getElementById('guess').innerText = data.guess;
                if(data.remaining) document.getElementById('stats').innerText = "Remaining Words: " + data.remaining;

                if(data.rotate !== undefined) document.getElementById('rotIn').value = data.rotate;
                if(data.cropT !== undefined) document.getElementById('cropTIn').value = data.cropT;
                if(data.cropB !== undefined) document.getElementById('cropBIn').value = data.cropB;
                if(data.cropL !== undefined) document.getElementById('cropLIn').value = data.cropL;
                if(data.cropR !== undefined) document.getElementById('cropRIn').value = data.cropR;

                // Reset button state when scan flow ends (success or failure)
                if(data.status && (data.status.startsWith("Scan Complete!") || data.status.startsWith("WINNER!") || data.status.startsWith("Cannot scan"))) {
                    isScanning = false;
                    const btn = document.getElementById('scanBtn');
                    btn.innerText = "Turn Scanner On";
                    btn.className = "btn";
                }
            };
            dataWs.onclose = () => {
                document.getElementById('status').innerText = "Data Disconnected. Retrying...";
                setTimeout(connectData, 1000);
            };
        }

        function connectCamera() {
            const camWs = new WebSocket(wsProtocol + '://' + location.host + '/camera');
            camWs.binaryType = 'blob';
            let lastUrl;

            camWs.onmessage = (event) => {
                document.getElementById('diag').innerText = "Receiving Video | Frame Size: " + event.data.size + " bytes";
                if (lastUrl) URL.revokeObjectURL(lastUrl);
                lastUrl = URL.createObjectURL(event.data);
                document.getElementById('cameraFeed').src = lastUrl;
            };

            camWs.onclose = () => {
                document.getElementById('diag').innerText = "Camera Stream Dropped. Retrying...";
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
// ---------------------------------------------------------
// THREAD 2: THE OPENCV & HOMOGRAPHY LOOP
// ---------------------------------------------------------
void visionLoop() {
    std::cout << "[VISION] Booting V4L2 Hardware Pipeline..." << std::endl;

    cv::VideoCapture cap(0, cv::CAP_V4L2);
    cap.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
    cap.set(cv::CAP_PROP_FRAME_WIDTH, 1640);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 1232);
    cap.set(cv::CAP_PROP_FPS, 15);

    if (!cap.isOpened()) {
        std::cerr << "[FATAL] V4L2 Camera failed to open!" << std::endl;
        return;
    }

    const int  negotiatedFourcc = static_cast<int>(cap.get(cv::CAP_PROP_FOURCC));
    const char fourccChars[] = {static_cast<char>(negotiatedFourcc & 0xFF),
                                static_cast<char>((negotiatedFourcc >> 8) & 0xFF),
                                static_cast<char>((negotiatedFourcc >> 16) & 0xFF),
                                static_cast<char>((negotiatedFourcc >> 24) & 0xFF),
                                '\0'};
    std::cout << "[VISION] Capture format=" << fourccChars << " size=" << cap.get(cv::CAP_PROP_FRAME_WIDTH) << "x"
              << cap.get(cv::CAP_PROP_FRAME_HEIGHT) << " fps=" << cap.get(cv::CAP_PROP_FPS) << std::endl;

    std::vector<uchar>       jpegBuffer;
    cv::Mat                  frame, rawFrame, gray, edges, binaryEdges, hsvFrame, greenMask, yellowMask;
    std::vector<cv::Point2f> lastBoardCorners(4);
    bool                     hasLastBoardCorners = false;
    int                      frameCounter = 0;
    auto                     lastFullResTime = std::chrono::steady_clock::now();

    while (true) {
        try {
            cap >> frame;
        } catch (...) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (frame.empty())
            continue;

        // --- 0. APPLY ADJUSTMENTS (ROTATION AND CROPPING) ---
        double angle = rotationDegVal.load();
        if (std::abs(angle) > 0.01) {
            cv::Point2f center((frame.cols - 1) / 2.0f, (frame.rows - 1) / 2.0f);
            cv::Mat rot = cv::getRotationMatrix2D(center, angle, 1.0);
            cv::warpAffine(frame, frame, rot, frame.size());
        }

        int cT = std::max(0, cropTopVal.load());
        int cB = std::max(0, cropBottomVal.load());
        int cL = std::max(0, cropLeftVal.load());
        int cR = std::max(0, cropRightVal.load());

        if (cL + cR < frame.cols && cT + cB < frame.rows) {
            cv::Rect roi(cL, cT, frame.cols - cL - cR, frame.rows - cT - cB);
            frame = frame(roi);
        }

        bool align = isAlignmentMode.load();

        if (align) {
            // Downscale immediately for fast 15fps alignment and minimal latency
            cv::resize(frame, frame, cv::Size(410, 308));
        } else {
            // Drop frames to maintain 1fps in full-res mode and clear the camera buffer
            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastFullResTime).count() < 1000) {
                continue;
            }
            lastFullResTime = now;

            // Downscale to half-resolution (820x616) to keep the processing lightweight for the Pi
            cv::resize(frame, frame, cv::Size(820, 616));
        }

        if (!align) {
            rawFrame = frame.clone();

            // --- 1. THE 3-IMAGE COLOR & MORPHOLOGICAL DETECTION ---
            cv::cvtColor(rawFrame, gray, cv::COLOR_BGR2GRAY);
            cv::cvtColor(rawFrame, hsvFrame, cv::COLOR_BGR2HSV);

            // User Idea: Extract distinct objects by color (Green and Yellow blobs)
            // This makes sure tiles are found even if edge glare completely destroys their borders!
            cv::Mat greenBlobs, yellowBlobs;
            cv::inRange(hsvFrame, cv::Scalar(40, 50, 45), cv::Scalar(95, 255, 255), greenBlobs);
            cv::inRange(hsvFrame, cv::Scalar(14, 50, 55), cv::Scalar(37, 255, 255), yellowBlobs);

            // Standard edge detection for "Empty" (dark/gray) un-guessed tiles
            cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);
            const double otsuThreshold = cv::threshold(gray, binaryEdges, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
            const double cannyLow = std::max(20.0, otsuThreshold * 0.5);
            const double cannyHigh = std::max(cannyLow + 10.0, otsuThreshold * 1.4);
            cv::Canny(gray, edges, cannyLow, cannyHigh);
            cv::adaptiveThreshold(gray, binaryEdges, 255, cv::ADAPTIVE_THRESH_GAUSSIAN_C, cv::THRESH_BINARY_INV, 31, 4);

            // Combine Edge maps + Color Blobs into a single hyper-resilient map
            cv::bitwise_or(edges, binaryEdges, edges);
            cv::dilate(edges, edges, cv::Mat(), cv::Point(-1, -1), 1); // Thicken edges

            // Blast the solid color blobs into the edge image so contour logic naturally wraps them
            cv::bitwise_or(edges, greenBlobs, edges);
            cv::bitwise_or(edges, yellowBlobs, edges);

            // Increase morphological closing iter to ensure tile borders connect fully
            cv::morphologyEx(edges, edges, cv::MORPH_CLOSE, cv::Mat(), cv::Point(-1, -1), 2);

            std::vector<std::vector<cv::Point>> contours;
            // Use RETR_EXTERNAL instead of RETR_LIST so we only get the outer boundary of the tile, completely ignoring
            // the letters inside
            cv::findContours(edges, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

            struct TileCandidate {
                cv::Point2f center;
                double      area;
                cv::Rect    box;
            };

            std::vector<TileCandidate> tileCandidates;
            int                        rejectedByArea = 0;
            int                        rejectedByRatio = 0;
            const auto                 frameArea = static_cast<double>(frame.rows * frame.cols);

            // Lower the minimum area threshold significantly.
            // At 1280x720, frame area is 921,600.
            // 0.0001 * 921,600 = 92 pixels (~9.6 x 9.6 pixel square).
            const double minTileArea = frameArea * 0.0001;
            const double maxTileArea = frameArea * 0.06;

            // --- 2. EXTRACT SQUARE BOXES ---
            for (const auto &c: contours) {
                double area = cv::contourArea(c);
                if (area < minTileArea || area > maxTileArea) {
                    rejectedByArea++;
                    continue;
                }

                cv::Rect box = cv::boundingRect(c);
                double   ratio = (double) box.width / box.height;

                if (ratio > 0.55 && ratio < 1.65) {
                    cv::Point2f center(static_cast<float>(box.x) + static_cast<float>(box.width) * 0.5f,
                                       static_cast<float>(box.y) + static_cast<float>(box.height) * 0.5f);

                    bool duplicate = false;
                    for (const auto &existing: tileCandidates) {
                        if (cv::norm(existing.center - center) < 8.0f) {
                            duplicate = true;
                            break;
                        }
                    }

                    if (!duplicate) {
                        tileCandidates.push_back({center, area, box});
                    }
                } else {
                    rejectedByRatio++;
                }
            }

            // --- 3. GROUP INTO ROWS DIRECTLY (NO HOMOGRAPHY) ---
            std::vector<std::vector<TileCandidate>> rows;

            for (const auto &tile: tileCandidates) {
                bool placed = false;
                for (auto &row: rows) {
                    // If it is in the same horizontal band, add to row.
                    // We base this dynamically on the individual box's height,
                    // preventing rows from blurring together when zoomed out.
                    if (std::abs(row[0].center.y - tile.center.y) < (tile.box.height * 0.6f)) {
                        row.push_back(tile);
                        placed = true;
                        break;
                    }
                }
                if (!placed) {
                    rows.push_back({tile});
                }
            }

            std::vector<std::vector<TileCandidate>> validRows;
            for (auto &row: rows) {
                // A valid Wordle row has exactly 5 tiles
                if (row.size() == 5) {
                    // Sort left-to-right
                    std::sort(row.begin(), row.end(), [](const TileCandidate &a, const TileCandidate &b) {
                        return a.center.x < b.center.x;
                    });
                    validRows.push_back(row);
                }
            }

            // Sort top-to-bottom
            std::sort(validRows.begin(),
                      validRows.end(),
                      [](const std::vector<TileCandidate> &a, const std::vector<TileCandidate> &b) {
                          return a[0].center.y < b[0].center.y;
                      });

            // Draw HUD for identified tiles
            for (size_t r = 0; r < validRows.size(); ++r) {
                for (size_t c = 0; c < validRows[r].size(); ++c) {
                    cv::Scalar color = (r == currentAttempt) ? cv::Scalar(255, 0, 255) : cv::Scalar(100, 100, 100);
                    cv::rectangle(frame, validRows[r][c].box, color, 2);
                    cv::putText(frame,
                                std::to_string(r) + "," + std::to_string(c),
                                validRows[r][c].box.tl() + cv::Point(5, 15),
                                cv::FONT_HERSHEY_SIMPLEX,
                                0.4,
                                color,
                                1);
                }
            }

            if (++frameCounter % 30 == 0) {
                std::cout << "[VISION] candidates=" << tileCandidates.size() << " validRowsFound=" << validRows.size()
                          << std::endl;
            }

            // --- 4. SCAN LOGIC (DIRECT ITERATION ON IMAGE SQUARES) ---
            if (isScanning.exchange(false)) {
                if (currentAttempt >= 6) {
                    std::cout << "[WARN] Game Over! Max attempts reached." << std::endl;
                } else if (currentAttempt >= validRows.size()) {
                    std::cout << "[WARN] Cannot scan. Expected row " << currentAttempt << " not found!" << std::endl;
                    if (webLoop && webApp) {
                        json updatePayload;
                        updatePayload["status"] = "Cannot scan: expected row " + std::to_string(currentAttempt) +
                                                  " not clearly visible in grid.";
                        webLoop->defer([payload = updatePayload.dump()]() {
                            webApp->publish("data_stream", payload, uWS::OpCode::TEXT);
                        });
                    }
                } else {
                    std::cout << "[VISION] Analyzing Sqaure Pixels for Row " << currentAttempt << "..." << std::endl;

                    auto maskHitRatio = [](const cv::Mat &mask, const cv::Rect &roi) {
                        const int nonZero = cv::countNonZero(mask(roi));
                        return static_cast<double>(nonZero) / static_cast<double>(roi.area());
                    };

                    std::string                      resultState;
                    uint8_t                          feedbackCode = 0;
                    constexpr std::array<uint8_t, 5> powersOfThree = {1, 3, 9, 27, 81};
                    const auto                      &targetRow = validRows[currentAttempt];

                    for (int i = 0; i < 5; i++) {
                        const cv::Rect &tileBox = targetRow[i].box;

                        // Shrink the checking ROI slightly to avoid borders
                        int      pdX = std::max(1, (int) (tileBox.width * 0.15));
                        int      pdY = std::max(1, (int) (tileBox.height * 0.15));
                        cv::Rect checkRoi(
                            tileBox.x + pdX, tileBox.y + pdY, tileBox.width - pdX * 2, tileBox.height - pdY * 2);

                        const double greenRatio = maskHitRatio(greenBlobs, checkRoi);
                        const double yellowRatio = maskHitRatio(yellowBlobs, checkRoi);

                        char tileState = 'X';
                        if (greenRatio > 0.15 && greenRatio > yellowRatio * 1.20) {
                            tileState = 'G';
                            feedbackCode += 2 * powersOfThree[i];
                        } else if (yellowRatio > 0.15 && yellowRatio > greenRatio * 1.20) {
                            tileState = 'Y';
                            feedbackCode += 1 * powersOfThree[i];
                        }

                        resultState += tileState;
                        std::cout << "[VISION] Tile(" << currentAttempt << "," << i << ") G=" << greenRatio
                                  << " Y=" << yellowRatio << " -> " << tileState << std::endl;
                    }

                    std::cout << "[VISION] Row " << currentAttempt << " State: " << resultState << std::endl;
                    currentAttempt++; // Increment for the next turn!

                    // --- API INTEGRATION ---
                    json updatePayload;
                    {
                        std::lock_guard<std::mutex> lock(solverMutex);
                        currentState = WordleSolver::makeGuess(currentState, feedbackCode);
                        currentGuessStr = wordList[currentState.guessIndex];

                        updatePayload["status"] = "Scan Complete! Next guess: " + currentGuessStr;
                        updatePayload["guess"] = currentGuessStr;
                        updatePayload["remaining"] = currentState.possibleWords.size();

                        if (resultState == "GGGGG") {
                            updatePayload["status"] = "WINNER! Board Solved.";
                            currentAttempt = 0; // Reset for a new game
                        }
                    }

                    if (webLoop && webApp) {
                        webLoop->defer([payload = updatePayload.dump()]() {
                            webApp->publish("data_stream", payload, uWS::OpCode::TEXT);
                        });
                    }
                }
            }
        }


        cv::imencode(".jpg", frame, jpegBuffer, {cv::IMWRITE_JPEG_QUALITY, 50});

        if (jpegBuffer.empty())
            continue;
        std::string payload(jpegBuffer.begin(), jpegBuffer.end());

        if (webLoop && webApp) {
            webLoop->defer(
                [payload = std::move(payload)]() { webApp->publish("camera_stream", payload, uWS::OpCode::BINARY); });
        }
    }
}

// ---------------------------------------------------------
// THREAD 1: THE WEB SERVER
// ---------------------------------------------------------
int main() {
    std::cout << "[SYSTEM] Initializing Wordle Solver Engine..." << std::endl;

    loadCalibrationConfig();

    // Run the very first entropy pass to get the starting word
    currentState = WordleSolver::makeGuess();
    currentGuessStr = wordList[currentState.guessIndex];

    std::thread cameraThread(visionLoop);
    cameraThread.detach();

    uWS::App app;
    webApp = &app;

    app.get("/", [](auto *res, auto *req) { res->writeHeader("Content-Type", "text/html; charset=utf-8")->end(DASHBOARD_HTML); })

        .ws<PerSocketData>("/stream",
                           {.idleTimeout = 0,
                            .open =
                                [](auto *ws) {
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
                                        initialState["rotate"] = rotationDegVal.load();
                                        initialState["cropT"]  = cropTopVal.load();
                                        initialState["cropB"]  = cropBottomVal.load();
                                        initialState["cropL"]  = cropLeftVal.load();
                                        initialState["cropR"]  = cropRightVal.load();

                                        ws->send(initialState.dump(), uWS::OpCode::TEXT);
                                    } catch (...) {
                                        std::cerr << "[WEB] Failed to send initial state." << std::endl;
                                    }
                                },
                            .message =
                                [](auto *ws, std::string_view message, uWS::OpCode opCode) {
                                    try {
                                        auto payload = json::parse(message);
                                        if (payload.value("command", "") == "toggle_scan") {
                                            isScanning.store(true);
                                            std::cout << "[SYSTEM] Scanner Requested." << std::endl;
                                        } else if (payload.value("command", "") == "toggle_align") {
                                            isAlignmentMode.store(!isAlignmentMode.load());
                                            std::cout << "[SYSTEM] Alignment Mode Toggled: "
                                                      << (isAlignmentMode.load() ? "ON" : "OFF") << std::endl;
                                        } else if (payload.value("command", "") == "adjust") {
                                            rotationDegVal.store(payload.value("rotate", 0.0));
                                            cropTopVal.store(payload.value("cropT", 0));
                                            cropBottomVal.store(payload.value("cropB", 0));
                                            cropLeftVal.store(payload.value("cropL", 0));
                                            cropRightVal.store(payload.value("cropR", 0));
                                            saveCalibrationConfig();
                                        }
                                    } catch (...) {}
                                },
                            .close =
                                [](auto *ws, int code, std::string_view message) {
                                    std::cout << "[WEB] Data Disconnected. Code: " << code << std::endl;
                                }})

        .ws<PerSocketData>("/camera",
                           {.compression = uWS::DISABLED,
                            .maxPayloadLength = 16 * 1024 * 1024,
                            .idleTimeout = 0,
                            .maxBackpressure = 16 * 1024 * 1024,
                            .open =
                                [](auto *ws) {
                                    ws->subscribe("camera_stream");
                                    std::cout << "[WEB] Camera Feed Connected." << std::endl;
                                },
                            .message = [](auto *ws, std::string_view message, uWS::OpCode opCode) {},
                            .close =
                                [](auto *ws, int code, std::string_view message) {
                                    std::cout << "[WEB] Camera Feed Disconnected. Code: " << code << std::endl;
                                }})

        .listen(9001,
                [](auto *listen_socket) {
                    if (listen_socket) {
                        webLoop = uWS::Loop::get();
                        std::cout << "[SYSTEM] Dashboard live at http://localhost:9001" << std::endl;
                    }
                })
        .run();

    return 0;
}
