from eth_account import Account
from eth_account.messages import encode_defunct
import secrets

class CryptographicHandshake:
    """
    Proof-of-Handoff (PoH) Module.
    Simulates a cryptographic handshake between two agents (e.g., via local NFC/Bluetooth).
    """
    def __init__(self):
        # Generate temporary offline keys for the agents
        self.agent_keys = {}

    def register_agent(self, agent_id):
        priv_key = "0x" + secrets.token_hex(32)
        acct = Account.from_key(priv_key)
        self.agent_keys[agent_id] = acct
        return acct.address

    def execute_handshake(self, package_id, sender_id, receiver_id):
        """
        Step 1: Sender creates a payload "Transferring Package X to Receiver Y"
        Step 2: Receiver signs this payload, proving they accept it.
        Step 3: Sender countersigns it, finalizing the PoH.
        """
        print(f"\n[PoH] Initiating Cryptographic Handshake for Package {package_id}")
        sender_acct = self.agent_keys[sender_id]
        receiver_acct = self.agent_keys[receiver_id]

        # Construct the message
        message_str = f"Handoff|Pkg:{package_id}|From:{sender_acct.address}|To:{receiver_acct.address}"
        encoded_msg = encode_defunct(text=message_str)

        # Receiver signs to accept
        receiver_sig = Account.sign_message(encoded_msg, private_key=receiver_acct.key)
        print(f"  -> {receiver_id} Signed Acceptance: {receiver_sig.signature.hex()[:20]}...")

        # Sender signs to release
        sender_sig = Account.sign_message(encoded_msg, private_key=sender_acct.key)
        print(f"  -> {sender_id} Signed Release: {sender_sig.signature.hex()[:20]}...")

        # In a real system, these signatures are bundled and sent to the Smart Contract.
        # The contract uses `ecrecover` to verify both parties agreed to the exact same terms.
        print("[PoH] Handshake Complete. Payload ready for Blockchain transmission.\n")
        
        return {
            "message": message_str,
            "sender_sig": sender_sig.signature.hex(),
            "receiver_sig": receiver_sig.signature.hex()
        }

if __name__ == "__main__":
    poh = CryptographicHandshake()
    addr_a = poh.register_agent("agent_0")
    addr_b = poh.register_agent("agent_1")
    
    print(f"Agent 0 Address: {addr_a}")
    print(f"Agent 1 Address: {addr_b}")
    
    proof = poh.execute_handshake(package_id=101, sender_id="agent_0", receiver_id="agent_1")
