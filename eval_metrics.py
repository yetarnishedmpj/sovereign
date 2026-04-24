import numpy as np
import random
from collections import deque

class MockRLlibSovereignSwarm:
    def __init__(self, config):
        self.grid_size = config.get("grid_size", 10)
        self.num_agents = config.get("num_agents", 3)
        self.max_battery = config.get("max_battery", 100)
        self.num_obstacles = config.get("num_obstacles", 5)
        self.agent_ids = [f"agent_{i}" for i in range(self.num_agents)]
        
        # Economic State
        self.escrow_balance = 0.0
        self.agent_wallets = {aid: {"earnings": 0.0, "reputation": 100, "stake": 0.01} for aid in self.agent_ids}

    def reset(self):
        # Generate Obstacles
        self.obstacles = []
        for _ in range(self.num_obstacles):
            self.obstacles.append([random.randint(1, self.grid_size-2), random.randint(1, self.grid_size-2)])
            
        self.wind_vector = [random.choice([-1, 0, 1]), random.choice([-1, 0, 1])]
        self.package_target = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
        while self.package_target in self.obstacles:
            self.package_target = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]

        self.agents = {}
        for i, aid in enumerate(self.agent_ids):
            pos = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
            while pos in self.obstacles or pos == self.package_target:
                pos = [random.randint(0, self.grid_size-1), random.randint(0, self.grid_size-1)]
            self.agents[aid] = {"pos": pos, "battery": self.max_battery, "has_package": (i==0)}
        
        self.escrow_balance = 0.5 # Default delivery fee in ETH
        return {}, {}

    def get_path(self, start, end):
        """BFS Pathfinding to avoid obstacles"""
        queue = deque([[start]])
        seen = {tuple(start)}
        while queue:
            path = queue.popleft()
            x, y = path[-1]
            if [x, y] == end:
                return path
            for dx, dy in [(0, 1), (0, -1), (1, 0), (-1, 0)]:
                nx, ny = x + dx, y + dy
                if 0 <= nx < self.grid_size and 0 <= ny < self.grid_size and \
                   [nx, ny] not in self.obstacles and (nx, ny) not in seen:
                    queue.append(path + [[nx, ny]])
                    seen.add((nx, ny))
        return [start] # No path found

    def step(self, actions):
        terminateds = {"__all__": False}
        for aid, action in actions.items():
            agent = self.agents[aid]
            if agent["battery"] <= 0: continue

            if action in [0, 1, 2, 3]:
                # Wind resistance logic
                drain = 1.0
                move = [[0, 1], [0, -1], [1, 0], [-1, 0]][action]
                if move[0] == -self.wind_vector[0]: drain += 1.0
                if move[1] == -self.wind_vector[1]: drain += 1.0
                
                agent["battery"] -= drain
                new_pos = [agent["pos"][0] + move[0], agent["pos"][1] + move[1]]
                if 0 <= new_pos[0] < self.grid_size and 0 <= new_pos[1] < self.grid_size and \
                   new_pos not in self.obstacles:
                    agent["pos"] = new_pos
            
            elif action == 4: # Wait
                agent["battery"] -= 0.2
            
            elif action == 5:
                # Handoff OR Salvage Logic
                if agent["has_package"]:
                    # Standard Handoff
                    for oid, other in self.agents.items():
                        if oid != aid and other["pos"] == agent["pos"] and other["battery"] > 10:
                            agent["has_package"] = False
                            other["has_package"] = True
                            payout = self.escrow_balance * 0.2
                            self.escrow_balance -= payout
                            self.agent_wallets[aid]["earnings"] += payout
                            self.agent_wallets[aid]["reputation"] += 5
                            break
                else:
                    # SALVAGE: If no one has a package (carrier crashed), this agent can pick it up
                    any_carrier_alive = any(a["has_package"] and a["battery"] > 0 for a in self.agents.values())
                    if not any_carrier_alive:
                        # Find the "dropped" package (last known pos of crashed carrier)
                        for oid, other in self.agents.items():
                            if other["has_package"] and other["battery"] <= 0 and other["pos"] == agent["pos"]:
                                other["has_package"] = False
                                agent["has_package"] = True
                                self.agent_wallets[aid]["reputation"] += 10 # Reward for salvage
                                break
            
            if agent["has_package"] and agent["pos"] == self.package_target:
                # Final Reward Logic
                self.agent_wallets[aid]["earnings"] += self.escrow_balance
                self.agent_wallets[aid]["reputation"] += 20
                self.escrow_balance = 0
                terminateds["__all__"] = True
                
        return {}, {}, terminateds, {}, {}
