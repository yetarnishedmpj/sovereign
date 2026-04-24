import streamlit as st
import numpy as np
import pandas as pd
import plotly.express as px
import plotly.graph_objects as go
from crypto_poh import CryptographicHandshake
from eval_metrics import MockRLlibSovereignSwarm

# Page Config
st.set_page_config(page_title="Sovereign Swarm Command", layout="wide", page_icon="🛸")

st.markdown("""
    <style>
    .main { background-color: #0b0e14; }
    div[data-testid="stMetricValue"] { font-size: 24px; color: #00d4ff; }
    .stDataFrame { border: 1px solid #1f2937; }
    </style>
    """, unsafe_allow_html=True)

st.title("🛰️ Sovereign Swarm: Mission Command Center")

# Sidebar - Config
st.sidebar.header("🕹️ Fleet Control")
grid_size = st.sidebar.slider("Sector Size", 10, 40, 20)
num_agents = st.sidebar.slider("Swarm Size", 2, 12, 5)
num_obstacles = st.sidebar.slider("Obstacle Density", 0, 30, 10)

# Initialize Session State
if 'env' not in st.session_state:
    st.session_state.env = MockRLlibSovereignSwarm(config={
        "grid_size": grid_size, "num_agents": num_agents, "num_obstacles": num_obstacles
    })
    st.session_state.poh_module = CryptographicHandshake()
    for aid in st.session_state.env.agent_ids:
        st.session_state.poh_module.register_agent(aid)
    
    st.session_state.env.reset()
    st.session_state.history = {"efficiency": [], "throughput": []}
    st.session_state.blockchain_log = []

# --- TOP ROW: HUD METRICS ---
m_escrow, m_wind, m_health, m_delivered = st.columns(4)
m_escrow.metric("Escrow Balance", f"Ξ {st.session_state.env.escrow_balance:.4f}")
wind = st.session_state.env.wind_vector
m_wind.metric("Wind Vector", f"[{wind[0]}, {wind[1]}]")
alive_agents = sum(1 for a in st.session_state.env.agents.values() if a["battery"] > 0)
m_health.metric("Fleet Integrity", f"{(alive_agents/num_agents)*100:.0f}%")
m_delivered.metric("Mission Status", "IN PROGRESS")

st.divider()

col_left, col_right = st.columns([1.5, 1])

with col_left:
    st.subheader("🛰️ Live Tactical Feed")
    
    # Visualization Matrix
    vis_grid = np.zeros((grid_size, grid_size))
    for ob in st.session_state.env.obstacles: vis_grid[ob[1], ob[0]] = 1
    tx, ty = st.session_state.env.package_target
    vis_grid[ty, tx] = 2
    for aid, agent in st.session_state.env.agents.items():
        if agent["battery"] <= 0: continue
        ax, ay = agent["pos"]
        vis_grid[ay, ax] = 4 if agent["has_package"] else 3

    color_scale = [[0, "#0b0e14"], [0.25, "#ff4b4b"], [0.5, "#00ff00"], [0.75, "#00d4ff"], [1, "#ffcc00"]]
    fig = px.imshow(vis_grid, color_continuous_scale=color_scale, origin="lower")
    fig.update_layout(coloraxis_showscale=False, margin=dict(l=0, r=0, t=0, b=0), height=600)
    st.plotly_chart(fig, use_container_width=True)

with col_right:
    st.subheader("📊 Swarm Economics & Stats")
    
    # Wallet Table
    wallet_data = []
    for aid, wallet in st.session_state.env.agent_wallets.items():
        agent = st.session_state.env.agents[aid]
        wallet_data.append({
            "Agent": aid.upper(),
            "Wallet (ETH)": f"{wallet['earnings']:.4f}",
            "Reputation": f"{wallet['reputation']} pts",
            "Battery": f"{max(0, agent['battery']):.1f}%",
            "State": "📦 CARRIER" if agent["has_package"] else ("💀 DEAD" if agent["battery"] <= 0 else "🛰️ IDLE")
        })
    st.dataframe(pd.DataFrame(wallet_data), hide_index=True, use_container_width=True)

    # Real-time Chart
    st.subheader("📈 Efficiency Analysis")
    if st.session_state.history["efficiency"]:
        st.line_chart(st.session_state.history["efficiency"], height=200)

    # Console
    st.subheader("📟 Secure Ledger Log")
    with st.container(height=200, border=True):
        for log in reversed(st.session_state.blockchain_log):
            st.caption(log)

st.divider()

# --- BOTTOM ROW: CONTROLS ---
c1, c2, c3, c4 = st.columns(4)

with c1:
    if st.button("🚀 Step Mission (Smart A*)", use_container_width=True):
        for _ in range(3):
            actions = {}
            # Check who is the current active carrier (alive)
            carrier_id = next((aid for aid, a in st.session_state.env.agents.items() if a["has_package"] and a["battery"] > 0), None)
            
            # Check if there is a lost package (crashed carrier)
            crashed_carrier_id = next((aid for aid, a in st.session_state.env.agents.items() if a["has_package"] and a["battery"] <= 0), None)
            
            # Determine mission target for the rest of the swarm
            if carrier_id:
                # Mission is on track, standby agents intercept the current carrier
                swarm_target = st.session_state.env.agents[carrier_id]["pos"]
            elif crashed_carrier_id:
                # Mission is in SALVAGE mode, agents move to the crash site
                swarm_target = st.session_state.env.agents[crashed_carrier_id]["pos"]
            else:
                swarm_target = st.session_state.env.package_target # Should not happen in standard flow
            
            for aid, agent in st.session_state.env.agents.items():
                if agent["battery"] <= 0: continue
                
                # Path to Target
                final_target = st.session_state.env.package_target if aid == carrier_id else swarm_target
                path = st.session_state.env.get_path(agent["pos"], final_target)
                
                if len(path) > 1:
                    next_step = path[1]
                    dx, dy = next_step[0] - agent["pos"][0], next_step[1] - agent["pos"][1]
                    if dx == 1: actions[aid] = 2
                    elif dx == -1: actions[aid] = 3
                    elif dy == 1: actions[aid] = 0
                    elif dy == -1: actions[aid] = 1
                else:
                    # If standby agent reached the crashed carrier, attempt SALVAGE
                    if not carrier_id and crashed_carrier_id and agent["pos"] == swarm_target:
                        actions[aid] = 5 
                    else:
                        actions[aid] = 4 # Wait
                
                # Automatic Handoff Trigger (Only if mission is on track)
                if carrier_id and aid == carrier_id and agent["battery"] < 60:
                    peer_nearby = any(oid != aid and st.session_state.env.agents[oid]["pos"] == agent["pos"] for oid in st.session_state.env.agents)
                    if peer_nearby: actions[aid] = 5

            # Step Env
            old_carrier = next(aid for aid, a in st.session_state.env.agents.items() if a["has_package"])
            _, _, terminateds, _, _ = st.session_state.env.step(actions)
            new_carrier = next(aid for aid, a in st.session_state.env.agents.items() if a["has_package"])
            
            if new_carrier != old_carrier:
                st.session_state.blockchain_log.append(f"🔗 PoH SUCCESS: {old_carrier} -> {new_carrier}. Escrow Released.")
            
            # Metrics Logging
            avg_batt = np.mean([a["battery"] for a in st.session_state.env.agents.values()])
            st.session_state.history["efficiency"].append(avg_batt)
            
            if terminateds["__all__"]:
                st.session_state.blockchain_log.append("🏁 MISSION COMPLETE. All rewards distributed.")
                st.balloons()
                break
        st.rerun()

with c2:
    if st.button("🔄 System Reset", use_container_width=True):
        st.session_state.env.reset()
        st.session_state.history = {"efficiency": [], "throughput": []}
        st.session_state.blockchain_log = ["System Re-initialized."]
        st.rerun()

with c3:
    if st.button("💥 Chaos Monkey: Kill Carrier", use_container_width=True):
        cid = next(aid for aid, a in st.session_state.env.agents.items() if a["has_package"])
        st.session_state.env.agents[cid]["battery"] = 0
        st.session_state.blockchain_log.append(f"⚠️ CRITICAL FAILURE: Carrier {cid} offline.")
        st.session_state.blockchain_log.append(f"⚖️ SLASHING IMMINENT. Sender Refund triggered.")
        st.rerun()

with c4:
    st.info("💡 Drones now use BFS to navigate around obstacles and rendezvous for handoffs.")
