#ifndef BLOCKCHAIN_BRIDGE_HPP
#define BLOCKCHAIN_BRIDGE_HPP

#include <string>
#include <vector>

class BlockchainBridge {
private:
    std::vector<std::string> transaction_log;

public:
    BlockchainBridge();

    void register_agent(const std::string& address, double stake);
    void deposit_funds(int package_id, const std::string& sender_addr, double fee, int deadline_seconds);
    
    void trigger_handoff(int package_id, 
                         const std::string& agent_a_addr, 
                         const std::string& agent_b_addr, 
                         const std::string& message_hash, 
                         const std::string& sig_a, 
                         const std::string& sig_b);
                         
    void claim_final_reward(int package_id, const std::string& final_agent_addr, double payout);
    void slash_agent(const std::string& agent_addr, double penalty, int package_id);
    void refund_sender(int package_id, const std::string& sender_addr, double refund_amount);

    const std::vector<std::string>& get_logs() const;
    void add_log(const std::string& log);
    void clear_logs();
};

#endif // BLOCKCHAIN_BRIDGE_HPP
