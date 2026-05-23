# 🚁 Sovereign Swarm v1.0 (C++)

A decentralized, trustless logistics protocol where autonomous agent swarms self-organize package delivery using pathfinding, local peer-to-peer cryptographic Proof-of-Handoff handshakes, and Blockchain Smart Escrows.

This repository hosts the **C++ port** of the Sovereign Swarm simulation, replacing the original Python simulator. It features a lightweight, zero-dependency C++ web server that serves a premium, interactive real-time command dashboard.

---

## 🌟 Core Features

- **Multi-Agent Simulation**: Autonomous drones self-organizing rendezvous and package delivery on a grid sector.
- **BFS Pathfinder**: Drones calculate paths dynamically, navigating around No-Fly Zone obstacles.
- **Wind Dynamics**: Real-time wind vectors affecting battery drain (moving against the wind doubles drain).
- **Proof-of-Handoff (PoH)**: A cryptographic handshake simulation where agents sign acceptance and release messages.
- **Economic Escrow & Slashing**: Simulated smart contract ledger managing escrow deposits, micro-payments release upon successful handoff, carrier slashing on battery death, and refunds.
- **Autonomous Recovery (Salvage Mode)**: Drones automatically transition to Salvage Mode if the carrier crashes, routing to the crash site to recover the package.

---

## 🛠️ Project Structure

* **`include/` & `src/`**: Core C++ simulation classes (`SovereignSwarmEnv`, `CryptoPoH`, `BlockchainBridge`, `Orchestrator`, `WebServer`).
* **`web/`**: Dashboard frontend UI assets (HTML, CSS, JS) featuring custom canvas graphics and interactive simulation controls.
* **`SovereignSwarm.sol`**: Ethereum/Polygon Smart Contract managing logistics escrows on-chain.
* **`CMakeLists.txt` & `build.bat`**: Build configuration files.

---

## 🚀 Getting Started

### 1. Compile the Project
The project has **zero external library dependencies** (standard library only) and uses standard Windows Sockets (linked via `ws2_32.lib`).

You can build the project on Windows in one of the following ways:
* **Option A: Run `build.bat`** (Automatic)
  Simply double-click or run:
  ```cmd
  build.bat
  ```
  It will automatically detect `g++` (MinGW) or `cl` (MSVC) in your environment and compile the binary to `sovereign.exe`.

* **Option B: Use CMake**
  ```bash
  mkdir build
  cd build
  cmake ..
  cmake --build .
  ```

### 2. Run Mission Command
Execute the generated binary:
```cmd
sovereign.exe
```

### 3. Open Tactical Dashboard
Once running, open your web browser and navigate to:
```
http://localhost:8080
```
This serves a gorgeous dark-themed HUD control panel containing:
- **Tactical Map**: Live Canvas rendering drones (Standby, Carrier, Crashed), obstacles, and target.
- **Fleet Database**: Real-time health database tracking agent batteries, reputation, role, and wallets.
- **Secure Ledger Log**: Real-time terminal output showing simulated blockchain event logs.
- **Simulation Controllers**: Step simulation manually, reset the system, or trigger a carrier crash (Chaos Monkey) to witness salvage recovery.
