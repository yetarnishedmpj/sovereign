#include "SovereignSwarmEnv.hpp"
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <iostream>

SovereignSwarmEnv::SovereignSwarmEnv(int grid_size, int num_agents, int num_obstacles, double max_battery)
    : grid_size(grid_size), num_agents(num_agents), num_obstacles(num_obstacles), max_battery(max_battery) {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    reset();
}

bool SovereignSwarmEnv::is_obstacle(int x, int y) const {
    for (const auto& ob : obstacles) {
        if (ob.first == x && ob.second == y) {
            return true;
        }
    }
    return false;
}

void SovereignSwarmEnv::reset() {
    obstacles.clear();
    crashed_agents.clear();
    pending_handoffs.clear();
    is_done = false;
    package_lost = false;

    // Generate random obstacles (avoiding borders slightly if possible, or fully random)
    for (int i = 0; i < num_obstacles; ++i) {
        int ox = 1 + (std::rand() % (grid_size - 2));
        int oy = 1 + (std::rand() % (grid_size - 2));
        // Avoid duplicate obstacles
        if (!is_obstacle(ox, oy)) {
            obstacles.push_back({ox, oy});
        } else {
            --i; // retry
        }
    }

    // Dynamic wind vectors (-1, 0, or 1)
    int wx = (std::rand() % 3) - 1;
    int wy = (std::rand() % 3) - 1;
    wind_vector = {wx, wy};

    // Target position
    while (true) {
        int tx = std::rand() % grid_size;
        int ty = std::rand() % grid_size;
        if (!is_obstacle(tx, ty)) {
            package_target = {tx, ty};
            break;
        }
    }

    // Initialize agents
    agents.clear();
    for (int i = 0; i < num_agents; ++i) {
        std::string aid = "agent_" + std::to_string(i);
        int ax, ay;
        while (true) {
            ax = std::rand() % grid_size;
            ay = std::rand() % grid_size;
            if (!is_obstacle(ax, ay) && std::make_pair(ax, ay) != package_target) {
                break;
            }
        }
        
        agents[aid] = Agent{
            aid,
            ax,
            ay,
            max_battery,
            (i == 0), // agent_0 starts with package
            "",       // address registered later
            0.0,      // earnings
            100,      // reputation
            0.01      // stake
        };
    }
}

void SovereignSwarmEnv::step(const std::map<std::string, int>& action_dict) {
    if (is_done) return;

    std::vector<std::pair<std::string, std::string>> handoff_requests;

    for (const auto& [agent_id, action] : action_dict) {
        // Skip if already crashed
        if (crashed_agents.count(agent_id)) {
            continue;
        }

        auto& agent = agents[agent_id];

        // If out of battery, they crash
        if (agent.battery <= 0) {
            agent.battery = 0;
            crashed_agents.insert(agent_id);
            agent.reputation = std::max(0, agent.reputation - 50); // Slashing reputation
            continue;
        }

        int old_x = agent.x;
        int old_y = agent.y;

        int dx = 0, dy = 0;
        // Action Mapping: 0:N (+y), 1:S (-y), 2:E (+x), 3:W (-x), 4:Wait, 5:Handoff Request
        if (action == 0) dy = 1;
        else if (action == 1) dy = -1;
        else if (action == 2) dx = 1;
        else if (action == 3) dx = -1;

        int new_x = std::max(0, std::min(grid_size - 1, old_x + dx));
        int new_y = std::max(0, std::min(grid_size - 1, old_y + dy));

        // Obstacle Collision Check
        if (is_obstacle(new_x, new_y)) {
            new_x = old_x;
            new_y = old_y;
            agent.reputation = std::max(0, agent.reputation - 5); // hit penalty
        }

        agent.x = new_x;
        agent.y = new_y;

        // Wind Resistance Battery Drain Logic
        if (action >= 0 && action <= 3) {
            double drain = 1.0;
            // Moving against the wind doubles drain
            if (dx != 0 && dx == -wind_vector.first) {
                drain += 1.0;
            }
            if (dy != 0 && dy == -wind_vector.second) {
                drain += 1.0;
            }
            agent.battery -= drain;
        } else if (action == 4) { // Wait/Hover
            double hover_drain = (wind_vector.first == 0 && wind_vector.second == 0) ? 0.2 : 0.5;
            agent.battery -= hover_drain;
        } else if (action == 5) { // Handoff request
            if (agent.has_package) {
                // Find a peer at the exact same location with battery
                for (const auto& [other_id, other_agent] : agents) {
                    if (other_id != agent_id && other_agent.x == agent.x && other_agent.y == agent.y && !crashed_agents.count(other_id) && other_agent.battery > 0) {
                        handoff_requests.push_back({agent_id, other_id});
                        break;
                    }
                }
            }
        }

        // Clip battery to 0
        if (agent.battery < 0) {
            agent.battery = 0;
            crashed_agents.insert(agent_id);
            agent.reputation = std::max(0, agent.reputation - 50);
        }
    }

    // Process Handoffs
    for (const auto& [src, dest] : handoff_requests) {
        if (!crashed_agents.count(dest) && agents[src].has_package && !agents[dest].has_package) {
            agents[src].has_package = false;
            agents[dest].has_package = true;
            
            // Adjust reputation/earnings on simulation level
            agents[src].reputation += 5;
            agents[dest].reputation += 2;

            pending_handoffs.push_back({src, dest});
            std::cout << "[Env] Handoff Occurred: " << src << " -> " << dest << std::endl;
        }
    }

    // Check Delivery & Failure Conditions
    bool has_alive_carrier = false;
    for (const auto& [aid, agent] : agents) {
        if (agent.has_package) {
            if (crashed_agents.count(aid)) {
                package_lost = true;
                is_done = true;
                break;
            }
            if (agent.x == package_target.first && agent.y == package_target.second) {
                is_done = true;
                break;
            }
            has_alive_carrier = true;
        }
    }

    if (!has_alive_carrier && !is_done) {
        // If there's a crashed carrier and no one holds the package now, it is lost unless in Salvage mode
        // Wait, in Salvage mode we let the package stay at the crashed site so someone else can pick it up.
        // Let's check: did the package get picked up already? If not, is the carrier crashed?
        bool any_crashed_carrier = false;
        for (const auto& [aid, agent] : agents) {
            if (agent.has_package && crashed_agents.count(aid)) {
                any_crashed_carrier = true;
            }
        }
        if (any_crashed_carrier) {
            // Package is currently at a crashed agent's location.
            // In our advanced orchestrator / dashboard, we support SALVAGE mode.
            // So we don't immediately terminate, unless all agents are dead.
            bool any_alive = false;
            for (const auto& [aid, agent] : agents) {
                if (!crashed_agents.count(aid)) {
                    any_alive = true;
                    break;
                }
            }
            if (!any_alive) {
                package_lost = true;
                is_done = true;
            }
        } else {
            // No carrier exists at all? That shouldn't happen.
            package_lost = true;
            is_done = true;
        }
    }
}
