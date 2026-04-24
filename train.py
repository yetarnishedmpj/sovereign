import gymnasium as gym
import numpy as np
from env import SovereignSwarmEnv
from stable_baselines3 import PPO
from gymnasium import spaces

class SimplifiedSwarmEnv(gym.Env):
    """Wrapper to make it compatible with SB3's single-agent focus."""
    def __init__(self, **kwargs):
        self.env = SovereignSwarmEnv(**kwargs)
        # Joint observation space: concat all agent observations
        obs_dim = (6 + (self.env.num_agents - 1) * 2) * self.env.num_agents
        self.observation_space = spaces.Box(low=0, high=100, shape=(obs_dim,), dtype=np.float32)
        # Joint action space: discrete mapping of all agent actions
        self.action_space = spaces.Discrete(self.env.joint_action_space_size)

    def reset(self, **kwargs):
        obs_dict, info = self.env.reset(**kwargs)
        return self._flatten_obs(obs_dict), info

    def _flatten_obs(self, obs_dict):
        return np.concatenate([obs_dict[f"agent_{i}"] for i in range(self.env.num_agents)])

    def step(self, action):
        joint_action = self.env.action_to_joint(action)
        obs_dict, rewards, terminated, truncated, info = self.env.step(joint_action)
        
        # Reward for the whole swarm
        total_reward = sum(rewards.values())
        is_done = all(terminated.values())
        
        return self._flatten_obs(obs_dict), total_reward, is_done, any(truncated.values()), info

def train():
    print("Initializing training for Sovereign Swarm...")
    # Using a small grid for fast PoC training
    env = SimplifiedSwarmEnv(grid_size=5, num_agents=2, max_battery=50)
    
    model = PPO("MlpPolicy", env, verbose=1, learning_rate=0.0003)
    
    print("Starting training (10,000 steps)...")
    model.learn(total_timesteps=10000)
    
    model.save("swarm_model")
    print("Model saved as swarm_model.zip")

if __name__ == "__main__":
    train()
