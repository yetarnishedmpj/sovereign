#ifndef ORCHESTRATOR_HPP
#define ORCHESTRATOR_HPP

#include "SovereignSwarmEnv.hpp"
#include "CryptoPoH.hpp"
#include "BlockchainBridge.hpp"
#include <vector>
#include <utility>

class Orchestrator {
public:
    SovereignSwarmEnv env;
    CryptographicHandshake poh;
    BlockchainBridge bridge;
    
    int package_id;
    double escrow_balance;
    int step_count;
    bool is_salvage_mode;
    std::string crashed_carrier_id;

    Orchestrator(int grid_size = 20, int num_agents = 5, int num_obstacles = 10);

    void init_mission();
    void step_mission();
    
    std::vector<std::pair<int, int>> get_path(std::pair<int, int> start, std::pair<int, int> end);
    std::string get_status_json();
    void kill_carrier();
};

#endif // ORCHESTRATOR_HPP
