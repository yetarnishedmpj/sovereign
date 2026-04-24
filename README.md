# 🚁 Sovereign Swarm v1.0

A decentralized, trustless logistics protocol where autonomous agent swarms self-organize package delivery using Multi-Agent Reinforcement Learning (MARL) and Blockchain Smart Contracts.

## 🌟 Core Features
- **MARL Coordination:** Agents use BFS pathfinding and decentralized policies to negotiate routes and handoffs.
- **Proof-of-Handoff (PoH):** A cryptographic handshake (ECDSA) between agents that triggers on-chain payments.
- **Economic Security:** Smart contracts handle micro-escrow, automated fee release, and agent slashing for failures.
- **Autonomous Recovery:** The swarm automatically detects carrier crashes and initiates "Salvage Mode" to recover packages.

## 🛠️ Technical Stack
- **Simulation/AI:** Python, Gymnasium, Ray RLlib.
- **Blockchain:** Solidity (Ethereum/Polygon/L2).
- **Frontend:** Streamlit & Plotly (Tactical Mission Control).
- **Security:** ECDSA (via `eth-account`) for offline handshake signatures.

## 🚀 Getting Started

### 1. Install Dependencies
```bash
pip install streamlit numpy pandas plotly eth-account gymnasium
```

### 2. Launch Mission Control
```bash
streamlit run advanced_dashboard.py
```

## 🛰️ Architecture Overview
1. **The Grid:** A dynamic operational area with "No-Fly Zones" and wind vectors affecting battery drain.
2. **The Ledger:** A simulated blockchain recording each P2P handoff and fee release.
3. **The Swarm:** Autonomous drones that rendezvous based on battery health to ensure mission continuity.

---
*Built for the future of decentralized logistics.*
