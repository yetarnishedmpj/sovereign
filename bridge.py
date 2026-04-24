import time
from env import SovereignSwarmEnv
from web3 import Web3
import json

# Configuration
RPC_URL = "http://127.0.0.1:8545" # Local Ganache/Hardhat
CONTRACT_ADDRESS = "0x5FbDB2315678afecb367f032d93F642f64180aa3" # Example
PRIVATE_KEY = "0x..." # Agent Manager Key

# Mock ABI for example
ABI = json.loads('[{"inputs":[{"internalType":"uint256","name":"packageId","type":"uint256"},{"internalType":"address","name":"agentA","type":"address"},{"internalType":"address","name":"agentB","type":"address"}],"name":"executeHandoff","outputs":[],"stateMutability":"nonpayable","type":"function"}]')

class BlockchainBridge:
    def __init__(self, rpc_url, contract_address, abi):
        # Using a mock for this PoC if no connection available
        try:
            self.w3 = Web3(Web3.HTTPProvider(rpc_url))
            self.contract = self.w3.eth.contract(address=contract_address, abi=abi)
            self.connected = self.w3.is_connected()
        except:
            print("Web3 connection failed. Operating in MOCK mode.")
            self.connected = False

    def trigger_handoff(self, package_id, agent_a_addr, agent_b_addr):
        if self.connected:
            print(f"Triggering on-chain handoff: {agent_a_addr} -> {agent_b_addr}")
            # Real transaction logic would go here:
            # tx = self.contract.functions.executeHandoff(package_id, agent_a_addr, agent_b_addr).build_transaction(...)
            # signed_tx = self.w3.eth.account.sign_transaction(tx, PRIVATE_KEY)
            # self.w3.eth.send_raw_transaction(signed_tx.rawTransaction)
        else:
            print(f"[MOCK] Blockchain call: executeHandoff({package_id}, {agent_a_addr}, {agent_b_addr})")

def main():
    env = SovereignSwarmEnv(grid_size=5, num_agents=2)
    bridge = BlockchainBridge(RPC_URL, CONTRACT_ADDRESS, ABI)
    
    # Mock agent addresses
    agent_addresses = {
        0: "0x70997970C51812dc3A010C7d01b50e0d17dc79C8",
        1: "0x3C44CdDdB6a900fa2b585dd299e03d12FA4293BC"
    }

    obs, info = env.reset()
    package_id = 0 # Assume we deposited funds already
    
    print("Starting simulation...")
    for step in range(50):
        # Simple random policy + logic to force handoff if nearby
        actions = {}
        for i in range(env.num_agents):
            if env.agents[i]["pos"] == env.agents[1-i]["pos"] and env.agents[i]["has_package"]:
                actions[f"agent_{i}"] = 5 # Handoff
            else:
                actions[f"agent_{i}"] = env.action_space[f"agent_{i}"].sample()

        obs, rewards, terminated, truncated, info = env.step(actions)
        
        # Check for handoffs in env
        while env.handoff_occurred:
            src, dest = env.handoff_occurred.pop(0)
            bridge.trigger_handoff(package_id, agent_addresses[src], agent_addresses[dest])

        if any(terminated.values()):
            print("Delivery complete or agent out of battery.")
            break
            
        time.sleep(0.1)

if __name__ == "__main__":
    main()
