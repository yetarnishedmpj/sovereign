#ifndef CRYPTO_POH_HPP
#define CRYPTO_POH_HPP

#include <string>
#include <map>

struct HandshakeProof {
    std::string message;
    std::string message_hash;
    std::string sender_sig;
    std::string receiver_sig;
};

class CryptographicHandshake {
private:
    std::map<std::string, std::string> agent_keys; // agent_id -> private key
    std::map<std::string, std::string> agent_addresses; // agent_id -> address

    std::string generate_random_hex(int length);

public:
    std::string register_agent(const std::string& agent_id);
    HandshakeProof execute_handshake(int package_id, const std::string& sender_id, const std::string& receiver_id);
    
    std::string get_address(const std::string& agent_id) const;
};

#endif // CRYPTO_POH_HPP
