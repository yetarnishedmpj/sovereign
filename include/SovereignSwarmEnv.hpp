#ifndef SOVEREIGN_SWARM_ENV_HPP
#define SOVEREIGN_SWARM_ENV_HPP

#include <string>
#include <vector>
#include <map>
#include <set>
#include <utility>

struct Agent {
    std::string id;
    int x;
    int y;
    double battery;
    bool has_package;
    std::string address;
    double earnings;
    int reputation;
    double stake;
};

class SovereignSwarmEnv {
public:
    int grid_size;
    int num_agents;
    double max_battery;
    int num_obstacles;

    std::vector<std::pair<int, int>> obstacles;
    std::pair<int, int> wind_vector;
    std::pair<int, int> package_target;
    std::map<std::string, Agent> agents;
    std::vector<std::pair<std::string, std::string>> pending_handoffs;
    std::set<std::string> crashed_agents;
    bool is_done;
    bool package_lost;

    SovereignSwarmEnv(int grid_size = 20, int num_agents = 5, int num_obstacles = 10, double max_battery = 100.0);
    
    void reset();
    void step(const std::map<std::string, int>& action_dict);
    bool is_obstacle(int x, int y) const;
};

#endif // SOVEREIGN_SWARM_ENV_HPP
