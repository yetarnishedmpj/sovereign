#include "BlockchainBridge.hpp"
#include <iostream>
#include <sstream>

BlockchainBridge::BlockchainBridge() {
    transaction_log.push_back("Ledger Initialized.");
}

void BlockchainBridge::register_agent(const std::string& address, double stake) {
    std::stringstream ss;
    ss << "[Tx] AgentRegistered: " << address << " staked " << stake << " ETH";
    add_log(ss.str());
}

void BlockchainBridge::deposit_funds(int package_id, const std::string& sender_addr, double fee, int deadline_seconds) {
    std::stringstream ss;
    ss << "[Tx] PackageDeposited: ID " << package_id << " by sender " << sender_addr << " with fee " << fee << " ETH, deadline in " << deadline_seconds << "s";
    add_log(ss.str());
}

void BlockchainBridge::trigger_handoff(int package_id, 
                                     const std::string& agent_a_addr, 
                                     const std::string& agent_b_addr, 
                                     const std::string& message_hash, 
                                     const std::string& sig_a, 
                                     const std::string& sig_b) {
    std::stringstream ss;
    ss << "[Tx] HandoffExecuted: Pkg " << package_id << " | " << agent_a_addr.substr(0, 8) << "... -> " << agent_b_addr.substr(0, 8) << "... | Hash: " << message_hash.substr(0, 10) << "...";
    add_log(ss.str());
}

void BlockchainBridge::claim_final_reward(int package_id, const std::string& final_agent_addr, double payout) {
    std::stringstream ss;
    ss << "[Tx] FinalRewardClaimed: Pkg " << package_id << " by carrier " << final_agent_addr.substr(0, 8) << "... | Payout: " << payout << " ETH";
    add_log(ss.str());
}

void BlockchainBridge::slash_agent(const std::string& agent_addr, double penalty, int package_id) {
    std::stringstream ss;
    ss << "[Tx] AgentSlashed: Rogue/crashed carrier " << agent_addr.substr(0, 8) << "... slashed " << penalty << " ETH (Package ID: " << package_id << ")";
    add_log(ss.str());
}

void BlockchainBridge::refund_sender(int package_id, const std::string& sender_addr, double refund_amount) {
    std::stringstream ss;
    ss << "[Tx] PackageRefunded: Escrow release refund of " << refund_amount << " ETH to sender " << sender_addr.substr(0, 8) << "... (Package ID: " << package_id << ")";
    add_log(ss.str());
}

const std::vector<std::string>& BlockchainBridge::get_logs() const {
    return transaction_log;
}

void BlockchainBridge::add_log(const std::string& log) {
    transaction_log.push_back(log);
    std::cout << "[Blockchain] " << log << std::endl;
}

void BlockchainBridge::clear_logs() {
    transaction_log.clear();
    transaction_log.push_back("Ledger Reset.");
}
