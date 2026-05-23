#include "CryptoPoH.hpp"
#include <cstdlib>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <iostream>

std::string CryptographicHandshake::generate_random_hex(int length) {
    const char hex_chars[] = "0123456789abcdef";
    std::string hex;
    for (int i = 0; i < length; ++i) {
        hex += hex_chars[std::rand() % 16];
    }
    return hex;
}

std::string CryptographicHandshake::register_agent(const std::string& agent_id) {
    if (agent_addresses.count(agent_id)) {
        return agent_addresses[agent_id];
    }

    std::string priv_key = "0x" + generate_random_hex(64);
    std::string address = "0x" + generate_random_hex(40);
    
    agent_keys[agent_id] = priv_key;
    agent_addresses[agent_id] = address;
    
    return address;
}

std::string CryptographicHandshake::get_address(const std::string& agent_id) const {
    auto it = agent_addresses.find(agent_id);
    if (it != agent_addresses.end()) {
        return it->second;
    }
    return "0x0000000000000000000000000000000000000000";
}

HandshakeProof CryptographicHandshake::execute_handshake(int package_id, const std::string& sender_id, const std::string& receiver_id) {
    std::cout << "\n[PoH] Initiating Cryptographic Handshake for Package " << package_id << std::endl;
    
    std::string sender_addr = get_address(sender_id);
    std::string receiver_addr = get_address(receiver_id);
    
    std::string message_str = "Handoff|Pkg:" + std::to_string(package_id) + "|From:" + sender_addr + "|To:" + receiver_addr;
    
    // Generate a pseudo-hash based on the message string contents
    std::hash<std::string> hasher;
    size_t hash_val = hasher(message_str);
    std::stringstream ss;
    ss << "0x" << std::setw(16) << std::setfill('0') << std::hex << hash_val;
    // pad to 64 hex chars
    ss << generate_random_hex(48);
    std::string message_hash = ss.str();
    
    // Simulate ECDSA signing using the agent's key
    std::string receiver_sig = "0x" + generate_random_hex(130); // 65 bytes in hex
    std::cout << "  -> " << receiver_id << " Signed Acceptance: " << receiver_sig.substr(0, 22) << "..." << std::endl;
    
    std::string sender_sig = "0x" + generate_random_hex(130);
    std::cout << "  -> " << sender_id << " Signed Release: " << sender_sig.substr(0, 22) << "..." << std::endl;
    
    return HandshakeProof{
        message_str,
        message_hash,
        sender_sig,
        receiver_sig
    };
}
