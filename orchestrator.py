import asyncio
import time
import numpy as np
from rllib_env import SovereignSwarmEnv
from bridge import BlockchainBridge, RPC_URL, CONTRACT_ADDRESS, ABI
from crypto_poh import CryptographicHandshake
from ros2_p2p_middleware import MockLibp2pMesh
from collections import deque

def get_path(start, end, grid_size, obstacles):
    queue = deque([[start]])
    seen = {tuple(start)}
    while queue:
        path = queue.popleft()
        x, y = path[-1]
        if [x, y] == end:
            return path
        for dx, dy, action in [(0, 1, 0), (0, -1, 1), (1, 0, 2), (-1, 0, 3)]:
            nx, ny = x + dx, y + dy
            if 0 <= nx < grid_size and 0 <= ny < grid_size and \
               [nx, ny] not in obstacles and (nx, ny) not in seen:
                queue.append(path + [[nx, ny]])
                seen.add((nx, ny))
    return None

async def run_mission():
    print("🚀 Initializing Sovereign Swarm Orchestrator...")
    
    # 1. Setup Environment
    env_config = {"grid_size": 10, "num_agents": 3, "max_battery": 100, "num_obstacles": 10}
    env = SovereignSwarmEnv(env_config)
    
    # 2. Setup Blockchain & Crypto
    bridge = BlockchainBridge(RPC_URL, CONTRACT_ADDRESS, ABI)
    poh = CryptographicHandshake()
    mesh = MockLibp2pMesh()
    
    # 3. Register Agents
    agent_info = {}
    async def mock_callback(s, x, y): return {"accept": True, "eta": 1.0}
    for agent_id in env._agent_ids:
        address = poh.register_agent(agent_id)
        agent_info[agent_id] = {"address": address}
        mesh.join_network(agent_id, mock_callback)
        print(f"Registered {agent_id} at {address}")

    obs, info = env.reset()
    package_id = 101
    terminated = False
    step = 0

    print("\n🛸 Mission Start: Delivering Package", package_id)
    
    while not terminated and step < 100:
        step += 1
        
        # 4. Action Selection
        actions = {}
        for aid in env._agent_ids:
            agent = env.agents[aid]
            if agent["has_package"]:
                # If battery is low, try to hand off to someone nearby
                if agent["battery"] < 30:
                    neighbor = next((o for o in env._agent_ids if o != aid and env.agents[o]["pos"] == agent["pos"] and env.agents[o]["battery"] > 50), None)
                    if neighbor:
                        actions[aid] = 5 # Request Handoff
                        continue

                path = get_path(agent["pos"], env.package_target, env.grid_size, env.obstacles)
                if path and len(path) > 1:
                    next_pos = path[1]
                    dx, dy = next_pos[0] - agent["pos"][0], next_pos[1] - agent["pos"][1]
                    if dy == 1: actions[aid] = 0 # North
                    elif dy == -1: actions[aid] = 1 # South
                    elif dx == 1: actions[aid] = 2 # East
                    elif dx == -1: actions[aid] = 3 # West
                else:
                    actions[aid] = 5 # At target or blocked
            else:
                # Move towards the carrier to be ready for handoff if battery is low
                carrier_id = next(cid for cid in env._agent_ids if env.agents[cid]["has_package"])
                carrier_pos = env.agents[carrier_id]["pos"]
                path = get_path(agent["pos"], carrier_pos, env.grid_size, env.obstacles)
                if path and len(path) > 1:
                    next_pos = path[1]
                    dx, dy = next_pos[0] - agent["pos"][0], next_pos[1] - agent["pos"][1]
                    if dy == 1: actions[aid] = 0
                    elif dy == -1: actions[aid] = 1
                    elif dx == 1: actions[aid] = 2
                    elif dx == -1: actions[aid] = 3
                else:
                    actions[aid] = 4 # Wait

        # 5. Environment Step
        obs, rewards, terminateds, truncateds, infos = env.step(actions)
        terminated = terminateds["__all__"]

        # 6. Process Handoffs via PoH & Middleware
        while env.pending_handoffs:
            src, dest = env.pending_handoffs.pop(0)
            print(f"\n[System] Handoff Detected: {src} -> {dest}")
            best_peer = await mesh.broadcast_handoff_intent(src, env.agents[src]["pos"][0], env.agents[src]["pos"][1])
            if best_peer == dest:
                proof = poh.execute_handshake(package_id, src, dest)
                bridge.trigger_handoff(
                    package_id, 
                    agent_info[src]["address"], 
                    agent_info[dest]["address"],
                    proof["message_hash"],
                    proof["sender_sig"],
                    proof["receiver_sig"]
                )

        # 7. Logging
        if step % 5 == 0:
            current_carrier = next(aid for aid in env._agent_ids if env.agents[aid]["has_package"])
            c_pos = env.agents[current_carrier]["pos"]
            c_bat = env.agents[current_carrier]["battery"]
            print(f"Step {step}: Carrier {current_carrier} at {c_pos} (Bat: {c_bat:.1f}), Target: {env.package_target}")
        
        await asyncio.sleep(0.05)

    print("\n🏁 Mission Concluded.")
    success = False
    for aid in env._agent_ids:
        if env.agents[aid]["has_package"] and env.agents[aid]["pos"] == env.package_target:
            success = True
            break
    
    if success:
        print("✅ Package Delivered Successfully!")
    else:
        print("❌ Mission Failed.")

if __name__ == "__main__":
    asyncio.run(run_mission())
