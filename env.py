import gymnasium as gym
from gymnasium import spaces
import numpy as np
import random

class SovereignSwarmEnv(gym.Env):
    metadata = {"render_modes": ["human"], "render_fps": 4}

    def __init__(self, grid_size=10, num_agents=3, max_battery=100):
        super(SovereignSwarmEnv, self).__init__()
        self.grid_size = grid_size
        self.num_agents = num_agents
        self.max_battery = max_battery
        
        # Action space: 0:N, 1:S, 2:E, 3:W, 4:Wait, 5:Request Handoff
        self.action_space = spaces.Dict({
            f"agent_{i}": spaces.Discrete(6) for i in range(num_agents)
        })

        # Observation: [x, y, battery, has_package, target_x, target_y] + neighbors
        # For simplicity, let's say 6 + (num_agents-1)*2 (neighbor relative pos)
        obs_dim = 6 + (num_agents - 1) * 2
        self.observation_space = spaces.Dict({
            f"agent_{i}": spaces.Box(low=0, high=max(grid_size, max_battery), shape=(obs_dim,), dtype=np.float32)
            for i in range(num_agents)
        })

        self.reset()

    def reset(self, seed=None, options=None):
        super().reset(seed=seed)
        self.agents = []
        for i in range(self.num_agents):
            self.agents.append({
                "pos": [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)],
                "battery": self.max_battery,
                "has_package": False
            })
        
        # Package starts with agent 0
        self.agents[0]["has_package"] = True
        self.package_target = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
        self.handoff_occurred = [] # To be picked up by bridge

        return self._get_obs(), {}

    def _get_obs(self):
        obs = {}
        for i in range(self.num_agents):
            agent = self.agents[i]
            # [x, y, battery, has_package, tx, ty]
            o = [agent["pos"][0], agent["pos"][1], agent["battery"], float(agent["has_package"]), 
                 self.package_target[0], self.package_target[1]]
            
            # Add neighbor relative positions
            for j in range(self.num_agents):
                if i == j: continue
                o.append(self.agents[j]["pos"][0] - agent["pos"][0])
                o.append(self.agents[j]["pos"][1] - agent["pos"][1])
            
            obs[f"agent_{i}"] = np.array(o, dtype=np.float32)
        return obs

    def step(self, actions):
        rewards = {f"agent_{i}": 0 for i in range(self.num_agents)}
        terminated = {f"agent_{i}": False for i in range(self.num_agents)}
        truncated = {f"agent_{i}": False for i in range(self.num_agents)}
        
        handoff_request = None # (From, To)

        for i in range(self.num_agents):
            agent = self.agents[i]
            action = actions[f"agent_{i}"]
            
            if agent["battery"] <= 0:
                rewards[f"agent_{i}"] -= 10
                terminated[f"agent_{i}"] = True
                continue

            # Movement
            old_pos = list(agent["pos"])
            if action == 0: agent["pos"][1] = min(self.grid_size-1, agent["pos"][1] + 1) # N
            elif action == 1: agent["pos"][1] = max(0, agent["pos"][1] - 1) # S
            elif action == 2: agent["pos"][0] = min(self.grid_size-1, agent["pos"][0] + 1) # E
            elif action == 3: agent["pos"][0] = max(0, agent["pos"][0] - 1) # W
            
            if action in [0, 1, 2, 3]:
                agent["battery"] -= 1 # Move cost
            elif action == 4:
                agent["battery"] -= 0.1 # Idle cost
            elif action == 5: # Handoff request
                if agent["has_package"]:
                    # Find neighbor at same pos
                    for j in range(self.num_agents):
                        if i == j: continue
                        if self.agents[j]["pos"] == agent["pos"]:
                            handoff_request = (i, j)
                            break
            
            # Penalty for every step (encourage speed)
            rewards[f"agent_{i}"] -= 0.1

        # Execute Handoff
        if handoff_request:
            src, dest = handoff_request
            self.agents[src]["has_package"] = False
            self.agents[dest]["has_package"] = True
            rewards[f"agent_{src}"] += 5
            rewards[f"agent_{dest}"] += 2
            self.handoff_occurred.append((src, dest))
            print(f"Handoff: Agent {src} -> Agent {dest}")

        # Check for completion
        done = False
        for i in range(self.num_agents):
            if self.agents[i]["has_package"] and self.agents[i]["pos"] == self.package_target:
                rewards[f"agent_{i}"] += 20
                done = True
                break
        
        if done:
            for k in terminated: terminated[k] = True

        return self._get_obs(), rewards, terminated, truncated, {}

    def action_to_joint(self, action_idx):
        """Converts a single integer into a joint action dict for all agents."""
        actions = {}
        for i in range(self.num_agents):
            # Decompose the single integer into individual agent actions
            actions[f"agent_{i}"] = (action_idx // (6**i)) % 6
        return actions

    @property
    def joint_action_space_size(self):
        return 6 ** self.num_agents
