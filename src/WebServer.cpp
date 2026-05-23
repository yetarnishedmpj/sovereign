#include "WebServer.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <cstring>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #pragma comment(lib, "ws2_32.lib")
  typedef int socklen_t;
  typedef SOCKET socket_t;
  #define close_socket closesocket
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <unistd.h>
  typedef int socket_t;
  #define close_socket close
  #define INVALID_SOCKET -1
#endif

// Hardcoded embedded dashboard assets as robust fallbacks
const char* EMBEDDED_HTML = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Sovereign Swarm Tactical Command</title>
    <link rel="stylesheet" href="/style.css">
    <link href="https://fonts.googleapis.com/css2?family=Orbitron:wght@400;700&family=Rajdhani:wght@500;700&display=swap" rel="stylesheet">
</head>
<body>
    <div class="glow-container"></div>
    <header>
        <div class="logo">
            <span class="pulse-icon">🚁</span>
            <h1>SOVEREIGN SWARM <span>v1.0</span></h1>
        </div>
        <div class="hud-status">
            <span id="hud-mode">MODE: HEURISTIC / SMART A*</span>
        </div>
    </header>

    <main class="grid-container">
        <!-- Dashboard HUD Grid -->
        <section class="hud-metrics">
            <div class="metric-card">
                <div class="metric-label">ESCROW BALANCE</div>
                <div class="metric-value" id="val-escrow">Ξ 0.0000</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">WIND VECTOR</div>
                <div class="metric-value" id="val-wind">[0, 0]</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">FLEET INTEGRITY</div>
                <div class="metric-value" id="val-integrity">100%</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">MISSION STATUS</div>
                <div class="metric-value" id="val-status">IN PROGRESS</div>
            </div>
        </section>

        <section class="tactical-feed card">
            <div class="card-header">
                <h2>TACTICAL MAP</h2>
                <div class="grid-key">
                    <span class="key-item"><span class="color-box key-uav"></span> Standby</span>
                    <span class="key-item"><span class="color-box key-carrier"></span> Carrier</span>
                    <span class="key-item"><span class="color-box key-target"></span> Target</span>
                    <span class="key-item"><span class="color-box key-obs"></span> No-Fly Zone</span>
                    <span class="key-item"><span class="color-box key-crashed"></span> Crashed</span>
                </div>
            </div>
            <div class="canvas-wrapper">
                <canvas id="gridCanvas" width="500" height="500"></canvas>
            </div>
        </section>

        <section class="fleet-status card">
            <div class="card-header">
                <h2>FLEET DATABASE</h2>
            </div>
            <div class="table-wrapper">
                <table id="fleet-table">
                    <thead>
                        <tr>
                            <th>AGENT</th>
                            <th>BATTERY</th>
                            <th>WALLET</th>
                            <th>STAKE</th>
                            <th>REPUTATION</th>
                            <th>ROLE</th>
                        </tr>
                    </thead>
                    <tbody>
                        <!-- Populated by JS -->
                    </tbody>
                </table>
            </div>
        </section>

        <section class="ledger-logs card">
            <div class="card-header">
                <h2>SECURE LEDGER</h2>
            </div>
            <div class="console-log" id="console-output">
                <!-- Populated by JS -->
            </div>
        </section>

        <section class="control-panel">
            <button id="btn-step" class="btn primary">STEP MISSION (SMART A*)</button>
            <button id="btn-kill" class="btn warning">CHAOS MONKEY: KILL CARRIER</button>
            <button id="btn-reset" class="btn secondary">SYSTEM RESET</button>
        </section>
    </main>

    <script src="/main.js"></script>
</body>
</html>
)HTML";

const char* EMBEDDED_CSS = R"CSS(
:root {
    --bg-base: #07090e;
    --bg-card: rgba(15, 22, 36, 0.7);
    --border-color: rgba(0, 212, 255, 0.2);
    --border-glow: rgba(0, 212, 255, 0.4);
    --text-primary: #e2e8f0;
    --text-muted: #64748b;
    --neon-blue: #00d4ff;
    --neon-gold: #ffd700;
    --neon-red: #ff4b4b;
    --neon-green: #39ff14;
    --font-cyber: 'Rajdhani', sans-serif;
}

body {
    margin: 0;
    padding: 0;
    background-color: var(--bg-base);
    color: var(--text-primary);
    font-family: var(--font-cyber);
    font-size: 16px;
    letter-spacing: 0.05em;
    overflow-x: hidden;
}

.glow-container {
    position: fixed;
    top: 50%;
    left: 50%;
    width: 800px;
    height: 800px;
    background: radial-gradient(circle, rgba(0, 212, 255, 0.05) 0%, rgba(0,0,0,0) 70%);
    transform: translate(-50%, -50%);
    pointer-events: none;
    z-index: -1;
}

header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 15px 30px;
    background: rgba(10, 15, 26, 0.85);
    border-bottom: 2px solid var(--border-color);
    box-shadow: 0 4px 20px rgba(0, 0, 0, 0.5);
}

.logo {
    display: flex;
    align-items: center;
    gap: 15px;
}

.pulse-icon {
    font-size: 24px;
    animation: pulse 2s infinite ease-in-out;
}

@keyframes pulse {
    0% { transform: scale(1); filter: drop-shadow(0 0 2px var(--neon-blue)); }
    50% { transform: scale(1.1); filter: drop-shadow(0 0 10px var(--neon-blue)); }
    100% { transform: scale(1); filter: drop-shadow(0 0 2px var(--neon-blue)); }
}

h1 {
    font-family: 'Orbitron', sans-serif;
    font-size: 22px;
    margin: 0;
    color: var(--text-primary);
    text-shadow: 0 0 10px rgba(0, 212, 255, 0.5);
}

h1 span {
    font-size: 14px;
    color: var(--neon-blue);
    vertical-align: super;
}

.hud-status {
    font-family: 'Orbitron', sans-serif;
    color: var(--neon-blue);
    font-weight: bold;
    font-size: 14px;
    border: 1px solid var(--border-color);
    padding: 5px 15px;
    background: rgba(0, 212, 255, 0.05);
}

.grid-container {
    display: grid;
    grid-template-columns: 3fr 2fr;
    grid-gap: 20px;
    max-width: 1400px;
    margin: 20px auto;
    padding: 0 20px;
}

.hud-metrics {
    grid-column: span 2;
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    grid-gap: 15px;
}

.metric-card {
    background: var(--bg-card);
    border: 1px solid var(--border-color);
    padding: 15px;
    border-radius: 4px;
    box-shadow: 0 4px 10px rgba(0, 0, 0, 0.3);
    backdrop-filter: blur(10px);
}

.metric-label {
    font-size: 12px;
    color: var(--text-muted);
    font-weight: bold;
    margin-bottom: 5px;
}

.metric-value {
    font-family: 'Orbitron', sans-serif;
    font-size: 24px;
    color: var(--neon-blue);
    text-shadow: 0 0 8px rgba(0, 212, 255, 0.3);
}

.card {
    background: var(--bg-card);
    border: 1px solid var(--border-color);
    border-radius: 4px;
    padding: 20px;
    box-shadow: 0 8px 30px rgba(0, 0, 0, 0.4);
    backdrop-filter: blur(10px);
}

.card-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    border-bottom: 1px solid var(--border-color);
    padding-bottom: 10px;
    margin-bottom: 15px;
}

h2 {
    font-family: 'Orbitron', sans-serif;
    font-size: 16px;
    margin: 0;
    color: var(--text-primary);
}

.grid-key {
    display: flex;
    gap: 15px;
    font-size: 12px;
}

.key-item {
    display: flex;
    align-items: center;
    gap: 5px;
}

.color-box {
    width: 10px;
    height: 10px;
    border-radius: 2px;
}

.key-uav { background-color: var(--neon-blue); }
.key-carrier { background-color: var(--neon-gold); }
.key-target { background-color: #ff9900; }
.key-obs { background-color: var(--neon-red); }
.key-crashed { background-color: #374151; }

.canvas-wrapper {
    display: flex;
    justify-content: center;
    align-items: center;
    background: rgba(5, 8, 14, 0.9);
    border: 1px solid rgba(0, 212, 255, 0.1);
    padding: 10px;
}

#gridCanvas {
    max-width: 100%;
    height: auto;
    border: 1px solid var(--border-color);
}

.table-wrapper {
    overflow-x: auto;
}

table {
    width: 100%;
    border-collapse: collapse;
    font-size: 14px;
}

th, td {
    text-align: left;
    padding: 10px;
    border-bottom: 1px solid rgba(0, 212, 255, 0.05);
}

th {
    color: var(--text-muted);
    font-weight: bold;
    text-transform: uppercase;
}

.console-log {
    background: rgba(3, 5, 10, 0.95);
    border: 1px solid var(--border-color);
    height: 250px;
    font-family: monospace;
    font-size: 12px;
    padding: 15px;
    overflow-y: auto;
    color: #00ff66;
    line-height: 1.6;
}

.console-log .log-entry {
    margin-bottom: 8px;
    border-left: 2px solid var(--neon-green);
    padding-left: 8px;
}

.console-log .log-err {
    color: var(--neon-red);
    border-left-color: var(--neon-red);
}

.control-panel {
    grid-column: span 2;
    display: flex;
    justify-content: space-between;
    gap: 15px;
    margin-top: 10px;
}

.btn {
    flex: 1;
    font-family: 'Orbitron', sans-serif;
    font-weight: bold;
    padding: 14px;
    font-size: 14px;
    border: 1px solid var(--border-color);
    background: rgba(0, 212, 255, 0.1);
    color: var(--neon-blue);
    cursor: pointer;
    transition: all 0.3s ease;
    border-radius: 4px;
}

.btn:hover {
    background: var(--neon-blue);
    color: #000;
    box-shadow: 0 0 15px var(--border-glow);
}

.btn.primary {
    border-color: rgba(57, 255, 20, 0.3);
    background: rgba(57, 255, 20, 0.08);
    color: var(--neon-green);
}

.btn.primary:hover {
    background: var(--neon-green);
    color: #000;
    box-shadow: 0 0 15px rgba(57, 255, 20, 0.4);
}

.btn.warning {
    border-color: rgba(255, 75, 75, 0.3);
    background: rgba(255, 75, 75, 0.08);
    color: var(--neon-red);
}

.btn.warning:hover {
    background: var(--neon-red);
    color: #fff;
    box-shadow: 0 0 15px rgba(255, 75, 75, 0.4);
}

.btn.secondary {
    border-color: var(--border-color);
    background: rgba(255, 255, 255, 0.03);
    color: var(--text-primary);
}

.btn.secondary:hover {
    background: var(--text-primary);
    color: #000;
    box-shadow: 0 0 15px rgba(255, 255, 255, 0.2);
}
)CSS";

const char* EMBEDDED_JS = R"JS(
document.addEventListener("DOMContentLoaded", () => {
    const canvas = document.getElementById("gridCanvas");
    const ctx = canvas.getContext("2d");
    
    // Status metrics DOM elements
    const valEscrow = document.getElementById("val-escrow");
    const valWind = document.getElementById("val-wind");
    const valIntegrity = document.getElementById("val-integrity");
    const valStatus = document.getElementById("val-status");
    
    // Table and console DOM elements
    const fleetTableBody = document.querySelector("#fleet-table tbody");
    const consoleOutput = document.getElementById("console-output");
    
    // Buttons
    const btnStep = document.getElementById("btn-step");
    const btnKill = document.getElementById("btn-kill");
    const btnReset = document.getElementById("btn-reset");

    let lastState = null;

    async function fetchState() {
        try {
            const response = await fetch("/api/state");
            const data = await response.json();
            renderDashboard(data);
        } catch (err) {
            console.error("Error fetching state:", err);
        }
    }

    async function triggerAction(endpoint) {
        try {
            const response = await fetch(endpoint, { method: "POST" });
            const data = await response.json();
            renderDashboard(data);
        } catch (err) {
            console.error("Action error:", err);
        }
    }

    btnStep.addEventListener("click", () => triggerAction("/api/step"));
    btnKill.addEventListener("click", () => triggerAction("/api/kill"));
    btnReset.addEventListener("click", () => triggerAction("/api/reset"));

    function renderDashboard(state) {
        lastState = state;
        
        // HUD Metrics
        valEscrow.textContent = `Ξ ${state.escrow_balance.toFixed(4)}`;
        valWind.textContent = `[${state.wind_vector[0]}, ${state.wind_vector[1]}]`;
        
        let totalAgents = Object.keys(state.agents).length;
        let crashedCount = 0;
        for (let aid in state.agents) {
            if (state.agents[aid].is_crashed) crashedCount++;
        }
        let integrity = Math.round(((totalAgents - crashedCount) / totalAgents) * 100);
        valIntegrity.textContent = `${integrity}%`;
        
        if (state.is_done) {
            if (state.package_lost) {
                valStatus.textContent = "MISSION FAILED";
                valStatus.style.color = "#ff4b4b";
            } else {
                valStatus.textContent = "DELIVERED";
                valStatus.style.color = "#39ff14";
            }
        } else {
            valStatus.textContent = state.is_salvage_mode ? "SALVAGE MODE" : "IN PROGRESS";
            valStatus.style.color = state.is_salvage_mode ? "#ffd700" : "#00d4ff";
        }

        // Fleet Database Table
        fleetTableBody.innerHTML = "";
        for (let aid in state.agents) {
            const agent = state.agents[aid];
            const row = document.createElement("tr");
            
            let roleText = "STANDBY";
            let roleColor = "#00d4ff";
            if (agent.has_package) {
                roleText = "📦 CARRIER";
                roleColor = "#ffd700";
            }
            if (agent.is_crashed) {
                roleText = "💀 CRASHED";
                roleColor = "#ff4b4b";
            }

            row.innerHTML = `
                <td style="font-weight: bold; color: ${roleColor}">${agent.id.toUpperCase()}</td>
                <td style="color: ${agent.battery < 30 ? '#ff4b4b' : '#e2e8f0'}">${agent.battery.toFixed(1)}%</td>
                <td>Ξ ${agent.earnings.toFixed(4)}</td>
                <td>Ξ ${agent.stake.toFixed(4)}</td>
                <td>${agent.reputation} pts</td>
                <td style="font-weight: bold; color: ${roleColor}">${roleText}</td>
            `;
            fleetTableBody.appendChild(row);
        }

        // Logs
        consoleOutput.innerHTML = "";
        state.logs.forEach(log => {
            const entry = document.createElement("div");
            entry.className = "log-entry";
            if (log.includes("CRITICAL") || log.includes("slashed") || log.includes("Failed")) {
                entry.className = "log-entry log-err";
            }
            entry.textContent = log;
            consoleOutput.appendChild(entry);
        });
        consoleOutput.scrollTop = consoleOutput.scrollHeight;

        // Render Canvas Map
        drawMap(state);
    }

    function drawMap(state) {
        const size = canvas.width;
        const grid = state.grid_size;
        const cell = size / grid;

        ctx.clearRect(0, 0, size, size);

        // Draw grid lines
        ctx.strokeStyle = "rgba(0, 212, 255, 0.08)";
        ctx.lineWidth = 1;
        for (let i = 0; i <= grid; i++) {
            ctx.beginPath();
            ctx.moveTo(i * cell, 0);
            ctx.lineTo(i * cell, size);
            ctx.stroke();

            ctx.beginPath();
            ctx.moveTo(0, i * cell);
            ctx.lineTo(size, i * cell);
            ctx.stroke();
        }

        // Draw obstacles (No-Fly Zones)
        state.obstacles.forEach(ob => {
            ctx.fillStyle = "rgba(255, 75, 75, 0.4)";
            ctx.fillRect(ob[0] * cell + 2, ob[1] * cell + 2, cell - 4, cell - 4);
            ctx.strokeStyle = "#ff4b4b";
            ctx.lineWidth = 1.5;
            ctx.strokeRect(ob[0] * cell + 2, ob[1] * cell + 2, cell - 4, cell - 4);
            
            // Cross lines
            ctx.beginPath();
            ctx.moveTo(ob[0] * cell + 4, ob[1] * cell + 4);
            ctx.lineTo((ob[0] + 1) * cell - 4, (ob[1] + 1) * cell - 4);
            ctx.moveTo((ob[0] + 1) * cell - 4, ob[1] * cell + 4);
            ctx.lineTo(ob[0] * cell + 4, (ob[1] + 1) * cell - 4);
            ctx.stroke();
        });

        // Draw delivery target
        const tx = state.package_target[0];
        const ty = state.package_target[1];
        ctx.fillStyle = "rgba(255, 153, 0, 0.2)";
        ctx.fillRect(tx * cell + 2, ty * cell + 2, cell - 4, cell - 4);
        
        ctx.strokeStyle = "#ffaa00";
        ctx.lineWidth = 2;
        ctx.strokeRect(tx * cell + 2, ty * cell + 2, cell - 4, cell - 4);

        // Draw target crosshair
        ctx.beginPath();
        ctx.arc((tx + 0.5) * cell, (ty + 0.5) * cell, cell * 0.3, 0, 2 * Math.PI);
        ctx.stroke();

        // Draw agents
        for (let aid in state.agents) {
            const agent = state.agents[aid];
            const ax = agent.x;
            const ay = agent.y;
            const cx = (ax + 0.5) * cell;
            const cy = (ay + 0.5) * cell;

            if (agent.is_crashed) {
                // Crashed Drone
                ctx.fillStyle = "#374151";
                ctx.beginPath();
                ctx.arc(cx, cy, cell * 0.35, 0, 2 * Math.PI);
                ctx.fill();
                ctx.strokeStyle = "#ff4b4b";
                ctx.lineWidth = 2;
                ctx.stroke();
                
                // Draw X
                ctx.beginPath();
                ctx.moveTo(cx - 4, cy - 4);
                ctx.lineTo(cx + 4, cy + 4);
                ctx.moveTo(cx + 4, cy - 4);
                ctx.lineTo(cx - 4, cy + 4);
                ctx.stroke();
            } else if (agent.has_package) {
                // Active Carrier Drone (Glowing gold)
                ctx.shadowColor = "#ffd700";
                ctx.shadowBlur = 10;
                ctx.fillStyle = "#ffd700";
                ctx.beginPath();
                ctx.arc(cx, cy, cell * 0.38, 0, 2 * Math.PI);
                ctx.fill();
                ctx.shadowBlur = 0; // reset
                
                // Carrier detail circle
                ctx.strokeStyle = "#000";
                ctx.lineWidth = 1.5;
                ctx.beginPath();
                ctx.arc(cx, cy, cell * 0.2, 0, 2 * Math.PI);
                ctx.stroke();
            } else {
                // Standby Drone (Cyan/Blue)
                ctx.fillStyle = "#00d4ff";
                ctx.beginPath();
                ctx.arc(cx, cy, cell * 0.3, 0, 2 * Math.PI);
                ctx.fill();

                ctx.strokeStyle = "rgba(0, 0, 0, 0.5)";
                ctx.lineWidth = 1;
                ctx.stroke();
            }

            // Draw battery small indicator line below
            ctx.fillStyle = agent.battery < 30 ? "#ff4b4b" : "#39ff14";
            ctx.fillRect(ax * cell + cell * 0.15, (ay + 0.9) * cell, (cell * 0.7) * (agent.battery / 100), 2);
        }
    }

    // Auto-poll every 500ms
    setInterval(fetchState, 500);
    // Initial fetch
    fetchState();
});
JS";

WebServer::WebServer(int port) : port(port), is_running(false) {}

WebServer::~WebServer() {
    stop();
}

void WebServer::start(std::function<std::string()> get_state_cb,
                      std::function<void()> step_cb,
                      std::function<void()> reset_cb,
                      std::function<void()> kill_cb) {
    get_state_callback = get_state_cb;
    step_callback = step_cb;
    reset_callback = reset_cb;
    kill_callback = kill_cb;

    is_running = true;
    server_thread = std::thread(&WebServer::run, this);
    std::cout << "[WebServer] Running on http://localhost:" << port << std::endl;
}

void WebServer::stop() {
    if (is_running) {
        is_running = false;
        // Connect to self to unblock accept()
#ifdef _WIN32
        socket_t dummy_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in server_addr;
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);
        connect(dummy_sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
        close_socket(dummy_sock);
#else
        socket_t dummy_sock = socket(AF_INET, SOCK_STREAM, 0);
        struct sockaddr_in server_addr;
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        server_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        connect(dummy_sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
        close_socket(dummy_sock);
#endif
        if (server_thread.joinable()) {
            server_thread.join();
        }
    }
}

void WebServer::run() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[WebServer] WSAStartup failed" << std::endl;
        return;
    }
#endif

    socket_t server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == INVALID_SOCKET) {
        std::cerr << "[WebServer] Socket creation failed" << std::endl;
#ifdef _WIN32
        WSACleanup();
#endif
        return;
    }

    int opt = 1;
#ifdef _WIN32
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "[WebServer] Bind failed" << std::endl;
        close_socket(server_fd);
#ifdef _WIN32
        WSACleanup();
#endif
        return;
    }

    if (listen(server_fd, 10) < 0) {
        std::cerr << "[WebServer] Listen failed" << std::endl;
        close_socket(server_fd);
#ifdef _WIN32
        WSACleanup();
#endif
        return;
    }

    while (is_running) {
        sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        socket_t client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addr_len);
        
        if (client_fd == INVALID_SOCKET) {
            continue;
        }

        if (!is_running) {
            close_socket(client_fd);
            break;
        }

        handle_client((void*)client_fd);
    }

    close_socket(server_fd);
#ifdef _WIN32
    WSACleanup();
#endif
}

void WebServer::handle_client(void* client_socket) {
    socket_t client_fd = (socket_t)client_socket;
    char buffer[4096] = {0};
    int bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
    
    if (bytes_read <= 0) {
        close_socket(client_fd);
        return;
    }

    std::string request(buffer);
    std::string method, path;
    
    std::istringstream req_stream(request);
    req_stream >> method >> path;

    std::string response_content;
    std::string content_type = "text/html";
    std::string response_status = "200 OK";

    // Route checks
    if (method == "GET" && path == "/") {
        // Try reading file from disk first, fallback to embedded
        std::ifstream file("web/index.html");
        if (file.is_open()) {
            std::stringstream ss;
            ss << file.rdbuf();
            response_content = ss.str();
        } else {
            response_content = EMBEDDED_HTML;
        }
    } 
    else if (method == "GET" && path == "/style.css") {
        content_type = "text/css";
        std::ifstream file("web/style.css");
        if (file.is_open()) {
            std::stringstream ss;
            ss << file.rdbuf();
            response_content = ss.str();
        } else {
            response_content = EMBEDDED_CSS;
        }
    } 
    else if (method == "GET" && path == "/main.js") {
        content_type = "application/javascript";
        std::ifstream file("web/main.js");
        if (file.is_open()) {
            std::stringstream ss;
            ss << file.rdbuf();
            response_content = ss.str();
        } else {
            response_content = EMBEDDED_JS;
        }
    } 
    else if (method == "GET" && path == "/api/state") {
        content_type = "application/json";
        response_content = get_state_callback();
    } 
    else if (method == "POST" && path == "/api/step") {
        content_type = "application/json";
        step_callback();
        response_content = get_state_callback();
    } 
    else if (method == "POST" && path == "/api/reset") {
        content_type = "application/json";
        reset_callback();
        response_content = get_state_callback();
    } 
    else if (method == "POST" && path == "/api/kill") {
        content_type = "application/json";
        kill_callback();
        response_content = get_state_callback();
    } 
    else {
        response_status = "404 Not Found";
        response_content = "404 Not Found";
    }

    std::stringstream response;
    response << "HTTP/1.1 " << response_status << "\r\n"
             << "Content-Type: " << content_type << "\r\n"
             << "Content-Length: " << response_content.size() << "\r\n"
             << "Connection: close\r\n\r\n"
             << response_content;

    send(client_fd, response.str().c_str(), response.str().size(), 0);
    close_socket(client_fd);
}
