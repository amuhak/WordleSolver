//
// Created by amuhak on 3/27/2026.
//

#ifndef WORDLESOLVER_WEBSITE_H
#define WORDLESOLVER_WEBSITE_H

#include <string>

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
                <button id="resetBtn" class="btn" onclick="resetGuessState()">Reset Guess State</button>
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

        function resetGuessState() {
            if(dataWs && dataWs.readyState === WebSocket.OPEN) {
                dataWs.send(JSON.stringify({command: "reset_state"}));

                isScanning = false;
                const scanBtn = document.getElementById('scanBtn');
                scanBtn.innerText = "Turn Scanner On";
                scanBtn.className = "btn";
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


#endif //WORDLESOLVER_WEBSITE_H
