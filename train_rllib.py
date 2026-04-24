import ray
from ray.rllib.algorithms.ppo import PPOConfig
from ray.tune.registry import register_env
from rllib_env import RLlibSovereignSwarm
import os

def env_creator(env_config):
    return RLlibSovereignSwarm(env_config)

def train_rllib():
    print("Initializing Ray...")
    ray.init(ignore_reinit_error=True)

    register_env("SovereignSwarm-v0", env_creator)

    print("Configuring PPO Algorithm...")
    config = (
        PPOConfig()
        .environment("SovereignSwarm-v0", env_config={"grid_size": 10, "num_agents": 3, "max_battery": 100})
        .framework("torch")
        # Multi-agent setup: We can use a shared policy for all homogeneous agents
        .multi_agent(
            policies={"shared_policy"},
            policy_mapping_fn=lambda agent_id, episode, worker, **kwargs: "shared_policy",
        )
        .training(
            lr=5e-4,
            train_batch_size=4000,
        )
    )

    algo = config.build()
    
    print("Starting MARL Training via Ray RLlib (PPO)...")
    for i in range(10): # Short run for PoC
        result = algo.train()
        print(f"Iteration: {i}, Reward: {result['episode_reward_mean']:.2f}")

    # Save the trained policy
    checkpoint_dir = algo.save(os.getcwd() + "/rllib_checkpoint")
    print(f"Model saved to: {checkpoint_dir}")
    ray.shutdown()

if __name__ == "__main__":
    train_rllib()
