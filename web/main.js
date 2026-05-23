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
