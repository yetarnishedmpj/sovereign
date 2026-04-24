import streamlit as st
import numpy as np
import time
import pandas as pd
from env import SovereignSwarmEnv
from bridge import BlockchainBridge, ABI, CONTRACT_ADDRESS, RPC_URL
import os
from stable_baselines3 import PPO

# Load Model if exists
@st.cache_resource
def load_trained_model():
    if os.path.exists("swarm_model.zip"):
        return PPO.load("swarm_model.zip")
    return None

model = load_trained_model()

# Page Config
st.set_page_config(page_title="Sovereign Swarm Dashboard", layout="wide")
st.title("🚁 Sovereign Swarm: Decentralized Logistics Protocol")

# Sidebar - Config
st.sidebar.header("Simulation Config")
grid_size = st.sidebar.slider("Grid Size", 5, 20, 10)
num_agents = st.sidebar.slider("Number of Agents", 2, 5, 3)
battery_capacity = st.sidebar.slider("Battery Capacity", 50, 200, 100)

# Initialize Session State
if 'env' not in st.session_state:
    st.session_state.env = SovereignSwarmEnv(grid_size=grid_size, num_agents=num_agents, max_battery=battery_capacity)
    st.session_state.bridge = BlockchainBridge(RPC_URL, CONTRACT_ADDRESS, ABI)
    st.session_state.step = 0
    st.session_state.transactions = []

col1, col2 = st.columns([2, 1])

with col1:
    st.subheader("Grid Simulation")
    grid_display = np.zeros((grid_size, grid_size))
    
    # Target
    tx, ty = st.session_state.env.package_target
    grid_display[ty, tx] = 5 # Target marker
    
    # Agents
    for i, agent in enumerate(st.session_state.env.agents):
        ax, ay = agent["pos"]
        if agent["has_package"]:
            grid_display[ay, ax] = 10 # Package carrier
        else:
            grid_display[ay, ax] = 2 + i # Regular agent

    st.image(grid_display * 25, use_container_width=True, caption="Grid Visualization (Carrier = Brightest)")

with col2:
    st.subheader("Agent Status")
    agent_data = []
    for i, agent in enumerate(st.session_state.env.agents):
        agent_data.append({
            "Agent": f"Agent {i}",
            "Pos": f"({agent['pos'][0]}, {agent['pos'][1]})",
            "Battery": f"{agent['battery']:.1f}%",
            "Package": "📦" if agent["has_package"] else "❌"
        })
    st.table(pd.DataFrame(agent_data))

    st.subheader("Blockchain Log")
    if st.session_state.transactions:
        for tx in reversed(st.session_state.transactions[-5:]):
            st.info(tx)
    else:
        st.write("No transactions yet.")

# Controls
col_btn1, col_btn2, col_btn3 = st.columns(3)

with col_btn1:
    if st.button("Step Simulation (Heuristic)"):
        # Run a few steps
        for _ in range(3):
            actions = {}
            for i in range(num_agents):
                # Simple heuristic: move towards target if has package
                if st.session_state.env.agents[i]["has_package"]:
                    if st.session_state.env.agents[i]["pos"][0] < tx: actions[f"agent_{i}"] = 2
                    elif st.session_state.env.agents[i]["pos"][0] > tx: actions[f"agent_{i}"] = 3
                    elif st.session_state.env.agents[i]["pos"][1] < ty: actions[f"agent_{i}"] = 0
                    else: actions[f"agent_{i}"] = 1
                else:
                    actions[f"agent_{i}"] = st.session_state.env.action_space[f"agent_{i}"].sample()

            obs, rewards, terminated, truncated, info = st.session_state.env.step(actions)
            while st.session_state.env.handoff_occurred:
                src, dest = st.session_state.env.handoff_occurred.pop(0)
                st.session_state.transactions.append(f"Handoff: Agent {src} -> {dest}")
        st.rerun()

with col_btn2:
    if model and st.button("Run AI Policy (PPO)"):
        # Use trained model
        obs_dict = st.session_state.env._get_obs()
        flat_obs = np.concatenate([obs_dict[f"agent_{i}"] for i in range(num_agents)])
        
        # Add padding if the current num_agents doesn't match the model's trained size
        # (This is a simplified PoC, ideally num_agents is fixed for the model)
        action, _ = model.predict(flat_obs)
        joint_action = st.session_state.env.action_to_joint(action)
        
        obs, rewards, terminated, truncated, info = st.session_state.env.step(joint_action)
        while st.session_state.env.handoff_occurred:
            src, dest = st.session_state.env.handoff_occurred.pop(0)
            st.session_state.transactions.append(f"AI-Triggered Handoff: Agent {src} -> {dest}")
        st.rerun()
    elif not model:
        st.info("Train the model first using `python train.py` to enable AI policy.")

with col_btn3:
    if st.button("Reset Simulation"):
        st.session_state.env = SovereignSwarmEnv(grid_size=grid_size, num_agents=num_agents, max_battery=battery_capacity)
        st.session_state.transactions = []
        st.rerun()
