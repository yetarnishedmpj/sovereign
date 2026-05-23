#include "Orchestrator.hpp"
#include <queue>
#include <map>
#include <set>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>

Orchestrator::Orchestrator(int grid_size, int num_agents, int num_obstacles)
    : env(grid_size, num_agents, num_obstacles, 100.0), package_id(101), escrow_balance(0.5), step_count(0), is_salvage_mode(false) {
    init_mission();
}

void Orchestrator::init_mission() {
    env.reset();
    bridge.clear_logs();
    step_count = 0;
    escrow_balance = 0.5;
    is_salvage_mode = false;
    crashed_carrier_id = "";

    // Register agents
    for (auto& [aid, agent] : env.agents) {
        std::string addr = poh.register_agent(aid);
        agent.address = addr;
        bridge.register_agent(addr, agent.stake);
    }

    // Mock sender address
    std::string sender_addr = "0x" + poh.get_address("sender");
    if (sender_addr == "0x0000000000000000000000000000000000000000") {
        // Just generate one
        poh.register_agent("sender");
        sender_addr = poh.get_address("sender");
    }

    bridge.deposit_funds(package_id, sender_addr, escrow_balance, 300);
}

std::vector<std::pair<int, int>> Orchestrator::get_path(std::pair<int, int> start, std::pair<int, int> end) {
    if (start == end) {
        return {start};
    }

    std::queue<std::vector<std::pair<int, int>>> q;
    q.push({start});
    
    std::set<std::pair<int, int>> visited;
    visited.insert(start);

    // BFS directions: N, S, E, W
    const std::vector<std::pair<int, int>> dirs = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};

    while (!q.empty()) {
        auto path = q.front();
        q.pop();
        
        auto curr = path.back();
        if (curr == end) {
            return path;
        }

        for (const auto& d : dirs) {
            int nx = curr.first + d.first;
            int ny = curr.second + d.second;
            std::pair<int, int> next_pos = {nx, ny};

            if (nx >= 0 && nx < env.grid_size && ny >= 0 && ny < env.grid_size) {
                if (!env.is_obstacle(nx, ny) && !visited.count(next_pos)) {
                    visited.insert(next_pos);
                    auto new_path = path;
                    new_path.push_back(next_pos);
                    q.push(new_path);
                }
            }
        }
    }

    return {start}; // Return start if no path exists
}

void Orchestrator::step_mission() {
    if (env.is_done) return;

    step_count++;
    std::map<std::string, int> actions;

    // Find the carrier
    std::string carrier_id = "";
    for (const auto& [aid, agent] : env.agents) {
        if (agent.has_package && !env.crashed_agents.count(aid)) {
            carrier_id = aid;
            break;
        }
    }

    // Identify target locations for pathfinding
    std::pair<int, int> active_target = env.package_target;

    // Check if carrier has crashed (meaning package is on a crashed drone)
    std::string dead_carrier_id = "";
    if (carrier_id.empty()) {
        for (const auto& [aid, agent] : env.agents) {
            if (agent.has_package && env.crashed_agents.count(aid)) {
                dead_carrier_id = aid;
                break;
            }
        }
    }

    // Update state flags
    if (!dead_carrier_id.empty()) {
        if (!is_salvage_mode) {
            is_salvage_mode = true;
            crashed_carrier_id = dead_carrier_id;
            
            // Slash agent's stake on blockchain
            auto& agent = env.agents[dead_carrier_id];
            bridge.slash_agent(agent.address, 0.005, package_id);
            agent.stake = std::max(0.0, agent.stake - 0.005);
        }
        active_target = {env.agents[dead_carrier_id].x, env.agents[dead_carrier_id].y};
    }

    // Determine actions
    for (const auto& [aid, agent] : env.agents) {
        if (env.crashed_agents.count(aid)) {
            continue;
        }

        if (aid == carrier_id) {
            // Active Carrier Behavior
            // If battery is low, check if any peer is at the same location to hand off
            bool peer_present = false;
            for (const auto& [oid, other] : env.agents) {
                if (oid != aid && other.x == agent.x && other.y == agent.y && !env.crashed_agents.count(oid)) {
                    peer_present = true;
                    break;
                }
            }

            if (agent.battery < 60.0 && peer_present) {
                actions[aid] = 5; // Handoff request
            } else {
                // Route to delivery target
                auto path = get_path({agent.x, agent.y}, env.package_target);
                if (path.size() > 1) {
                    int nx = path[1].first;
                    int ny = path[1].second;
                    if (ny > agent.y) actions[aid] = 0;      // N
                    else if (ny < agent.y) actions[aid] = 1; // S
                    else if (nx > agent.x) actions[aid] = 2; // E
                    else if (nx < agent.x) actions[aid] = 3; // W
                } else {
                    actions[aid] = 4; // Wait
                }
            }
        } else {
            // Standby/Salvage Agent Behavior
            // Route towards rendezvous point (carrier's pos or crash site)
            if (is_salvage_mode && agent.x == active_target.first && agent.y == active_target.second) {
                // Reach crashed site, try to salvage
                actions[aid] = 5;
            } else {
                auto path = get_path({agent.x, agent.y}, active_target);
                if (path.size() > 1) {
                    int nx = path[1].first;
                    int ny = path[1].second;
                    if (ny > agent.y) actions[aid] = 0;
                    else if (ny < agent.y) actions[aid] = 1;
                    else if (nx > agent.x) actions[aid] = 2;
                    else if (nx < agent.x) actions[aid] = 3;
                } else {
                    actions[aid] = 4; // Wait
                }
            }
        }
    }

    // Step the environment
    env.step(actions);

    // Process on-chain handoffs
    while (!env.pending_handoffs.empty()) {
        auto [src, dest] = env.pending_handoffs.front();
        env.pending_handoffs.erase(env.pending_handoffs.begin());

        auto proof = poh.execute_handshake(package_id, src, dest);
        bridge.trigger_handoff(
            package_id,
            env.agents[src].address,
            env.agents[dest].address,
            proof.message_hash,
            proof.sender_sig,
            proof.receiver_sig
        );

        // Smart contract payout simulation: release 20% of original 0.5 ETH = 0.1 ETH
        double payout = 0.1;
        env.agents[src].earnings += payout;
        escrow_balance -= payout;

        // If salvage just completed
        if (is_salvage_mode && dest != crashed_carrier_id) {
            is_salvage_mode = false;
            crashed_carrier_id = "";
            env.agents[dest].reputation += 10; // Salvage bonus
            bridge.add_log("[System] Salvage Success: Carrier " + dest + " recovered the package.");
        }
    }

    // Check if delivery concluded
    if (env.is_done) {
        if (env.package_lost) {
            // Refund sender
            std::string sender_addr = poh.get_address("sender");
            bridge.refund_sender(package_id, sender_addr, escrow_balance);
            escrow_balance = 0.0;
        } else {
            // Find who holds it
            std::string final_carrier = "";
            for (const auto& [aid, agent] : env.agents) {
                if (agent.has_package) {
                    final_carrier = aid;
                    break;
                }
            }
            if (!final_carrier.empty()) {
                auto& agent = env.agents[final_carrier];
                bridge.claim_final_reward(package_id, agent.address, escrow_balance);
                agent.earnings += escrow_balance;
                agent.reputation += 15;
                escrow_balance = 0.0;
            }
        }
    }
}

void Orchestrator::kill_carrier() {
    std::string carrier_id = "";
    for (const auto& [aid, agent] : env.agents) {
        if (agent.has_package && !env.crashed_agents.count(aid)) {
            carrier_id = aid;
            break;
        }
    }

    if (!carrier_id.empty()) {
        env.agents[carrier_id].battery = 0.0;
        env.crashed_agents.insert(carrier_id);
        std::cout << "[Orchestrator] Chaos Monkey: Killed carrier " << carrier_id << std::endl;
        bridge.add_log("⚠️ CRITICAL FAILURE: Carrier " + carrier_id + " offline via Chaos Monkey.");
        
        // Slash agent's stake on blockchain
        auto& agent = env.agents[carrier_id];
        bridge.slash_agent(agent.address, 0.005, package_id);
        agent.stake = std::max(0.0, agent.stake - 0.005);
        agent.reputation = std::max(0, agent.reputation - 50);

        is_salvage_mode = true;
        crashed_carrier_id = carrier_id;
    }
}

std::string Orchestrator::get_status_json() {
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"grid_size\": " << env.grid_size << ",\n";
    ss << "  \"num_agents\": " << env.num_agents << ",\n";
    ss << "  \"step_count\": " << step_count << ",\n";
    ss << "  \"escrow_balance\": " << std::fixed << std::setprecision(4) << escrow_balance << ",\n";
    ss << "  \"wind_vector\": [" << env.wind_vector.first << ", " << env.wind_vector.second << "],\n";
    ss << "  \"package_target\": [" << env.package_target.first << ", " << env.package_target.second << "],\n";
    ss << "  \"is_done\": " << (env.is_done ? "true" : "false") << ",\n";
    ss << "  \"package_lost\": " << (env.package_lost ? "true" : "false") << ",\n";
    ss << "  \"is_salvage_mode\": " << (is_salvage_mode ? "true" : "false") << ",\n";
    
    // Obstacles
    ss << "  \"obstacles\": [\n";
    for (size_t i = 0; i < env.obstacles.size(); ++i) {
        ss << "    [" << env.obstacles[i].first << ", " << env.obstacles[i].second << "]";
        if (i < env.obstacles.size() - 1) ss << ",\n";
    }
    ss << "\n  ],\n";

    // Agents
    ss << "  \"agents\": {\n";
    size_t agent_idx = 0;
    for (const auto& [aid, agent] : env.agents) {
        ss << "    \"" << aid << "\": {\n";
        ss << "      \"id\": \"" << agent.id << "\",\n";
        ss << "      \"x\": " << agent.x << ",\n";
        ss << "      \"y\": " << agent.y << ",\n";
        ss << "      \"battery\": " << std::fixed << std::setprecision(1) << agent.battery << ",\n";
        ss << "      \"has_package\": " << (agent.has_package ? "true" : "false") << ",\n";
        ss << "      \"address\": \"" << agent.address << "\",\n";
        ss << "      \"earnings\": " << std::fixed << std::setprecision(4) << agent.earnings << ",\n";
        ss << "      \"reputation\": " << agent.reputation << ",\n";
        ss << "      \"stake\": " << std::fixed << std::setprecision(4) << agent.stake << ",\n";
        ss << "      \"is_crashed\": " << (env.crashed_agents.count(aid) ? "true" : "false") << "\n";
        ss << "    }";
        if (++agent_idx < env.agents.size()) ss << ",\n";
    }
    ss << "\n  },\n";

    // Logs
    ss << "  \"logs\": [\n";
    const auto& logs = bridge.get_logs();
    for (size_t i = 0; i < logs.size(); ++i) {
        // Escaping double quotes in logs
        std::string escaped_log = logs[i];
        size_t pos = 0;
        while ((pos = escaped_log.find('"', pos)) != std::string::npos) {
            escaped_log.replace(pos, 1, "\\\"");
            pos += 2;
        }
        ss << "    \"" << escaped_log << "\"";
        if (i < logs.size() - 1) ss << ",\n";
    }
    ss << "\n  ]\n";
    ss << "}";

    return ss.str();
}
