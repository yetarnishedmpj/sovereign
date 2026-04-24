from ray.rllib.env.multi_agent_env import MultiAgentEnv
from gymnasium import spaces
import numpy as np
import random

class RLlibSovereignSwarm(MultiAgentEnv):
    """Ray RLlib compatible Multi-Agent Environment with Obstacles and Wind Vectors"""
    def __init__(self, config=None):
        super().__init__()
        config = config or {}
        self.grid_size = config.get("grid_size", 10)
        self.num_agents = config.get("num_agents", 3)
        self.max_battery = config.get("max_battery", 100)
        self.num_obstacles = config.get("num_obstacles", 5)
        
        self._agent_ids = [f"agent_{i}" for i in range(self.num_agents)]
        
        # 0:N, 1:S, 2:E, 3:W, 4:Wait, 5:Request Handoff
        self.action_space = spaces.Discrete(6)
        
        # [x, y, battery, has_package, tx, ty, wind_x, wind_y] + neighbor pos + obstacles
        obs_dim = 8 + (self.num_agents - 1) * 2 + (self.num_obstacles * 2)
        self.observation_space = spaces.Box(low=-self.grid_size, high=max(self.grid_size, self.max_battery), shape=(obs_dim,), dtype=np.float32)

    def reset(self, *, seed=None, options=None):
        # Generate Static Obstacles (No-Fly Zones)
        self.obstacles = []
        for _ in range(self.num_obstacles):
            self.obstacles.append([random.randint(1, self.grid_size-2), random.randint(1, self.grid_size-2)])
            
        # Generate Dynamic Wind Vector (-1, 0, or 1 for x and y drift)
        self.wind_vector = [random.choice([-1, 0, 1]), random.choice([-1, 0, 1])]

        self.agents = {}
        for i, agent_id in enumerate(self._agent_ids):
            # Ensure agents don't spawn inside obstacles
            while True:
                pos = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
                if pos not in self.obstacles:
                    break
            self.agents[agent_id] = {
                "pos": pos,
                "battery": self.max_battery,
                "has_package": False,
                "id": i
            }
        
        self.agents["agent_0"]["has_package"] = True
        
        # Target shouldn't be inside an obstacle
        while True:
            self.package_target = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
            if self.package_target not in self.obstacles:
                break
                
        self.pending_handoffs = []
        self.crashed_agents = set()

        return self._get_obs(), {}

    def _get_obs(self):
        obs = {}
        for agent_id in self._agent_ids:
            agent = self.agents[agent_id]
            o = [
                agent["pos"][0], agent["pos"][1], 
                agent["battery"], float(agent["has_package"]), 
                self.package_target[0], self.package_target[1],
                self.wind_vector[0], self.wind_vector[1]
            ]
            
            # Add neighbors
            for other_id in self._agent_ids:
                if other_id == agent_id: continue
                o.append(self.agents[other_id]["pos"][0] - agent["pos"][0])
                o.append(self.agents[other_id]["pos"][1] - agent["pos"][1])
                
            # Add obstacles relative to agent
            for ob in self.obstacles:
                o.append(ob[0] - agent["pos"][0])
                o.append(ob[1] - agent["pos"][1])
            
            obs[agent_id] = np.array(o, dtype=np.float32)
        return obs

    def step(self, action_dict):
        obs, rewards, terminateds, truncateds, infos = {}, {}, {}, {}, {}
        
        handoff_requests = []

        for agent_id, action in action_dict.items():
            if agent_id in self.crashed_agents:
                terminateds[agent_id] = True
                continue

            agent = self.agents[agent_id]
            rewards[agent_id] = -0.1 # Time penalty
            
            if agent["battery"] <= 0:
                rewards[agent_id] -= 15 # Severe penalty for running out of battery
                terminateds[agent_id] = True
                self.crashed_agents.add(agent_id)
                continue

            old_pos = list(agent["pos"])
            
            # Action Mapping: 0:N (+y), 1:S (-y), 2:E (+x), 3:W (-x)
            move_vector = [0, 0]
            if action == 0: move_vector = [0, 1]
            elif action == 1: move_vector = [0, -1]
            elif action == 2: move_vector = [1, 0]
            elif action == 3: move_vector = [-1, 0]

            new_pos = [
                max(0, min(self.grid_size-1, old_pos[0] + move_vector[0])),
                max(0, min(self.grid_size-1, old_pos[1] + move_vector[1]))
            ]
            
            # Obstacle Collision Check
            if new_pos in self.obstacles:
                new_pos = old_pos # Block movement
                rewards[agent_id] -= 5 # Penalty for hitting a building/no-fly zone
            
            agent["pos"] = new_pos
            
            # Wind Resistance Battery Drain Logic
            if action in [0, 1, 2, 3]:
                base_drain = 1.0
                # If moving against the wind, battery drain is doubled
                if move_vector[0] != 0 and move_vector[0] == -self.wind_vector[0]:
                    base_drain += 1.0
                if move_vector[1] != 0 and move_vector[1] == -self.wind_vector[1]:
                    base_drain += 1.0
                
                agent["battery"] -= base_drain
                
            elif action == 4: # Wait/Hover
                # Hovering in wind costs more than hovering in still air
                hover_drain = 0.2 if sum(abs(v) for v in self.wind_vector) == 0 else 0.5
                agent["battery"] -= hover_drain
                
            elif action == 5 and agent["has_package"]:
                for other_id in self._agent_ids:
                    if other_id != agent_id and self.agents[other_id]["pos"] == agent["pos"]:
                        handoff_requests.append((agent_id, other_id))
                        break

        # Process Handoffs
        for src, dest in handoff_requests:
            if dest not in self.crashed_agents:
                self.agents[src]["has_package"] = False
                self.agents[dest]["has_package"] = True
                rewards[src] += 10 # Increased reward for successful PoH initiation
                rewards[dest] += 5
                self.pending_handoffs.append((src, dest))

        # Check Delivery & Failure Conditions
        is_done = False
        package_lost = False
        
        # Did the carrier crash?
        for agent_id in self._agent_ids:
            if self.agents[agent_id]["has_package"] and agent_id in self.crashed_agents:
                package_lost = True
                is_done = True
                break
                
            # Or did they deliver it?
            if self.agents[agent_id]["has_package"] and self.agents[agent_id]["pos"] == self.package_target:
                rewards[agent_id] += 50 # Massive reward for final delivery
                is_done = True
                break
        
        terminateds["__all__"] = is_done
        truncateds["__all__"] = False
        
        if package_lost:
            # Penalize everyone if the package is destroyed (encourages safe handoffs)
            for agent_id in self._agent_ids:
                rewards[agent_id] -= 20
        
        for agent_id in self._agent_ids:
            if agent_id not in terminateds:
                terminateds[agent_id] = is_done
            truncateds[agent_id] = False

        return self._get_obs(), rewards, terminateds, truncateds, infos
