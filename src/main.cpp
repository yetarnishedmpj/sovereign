#include "Orchestrator.hpp"
#include "WebServer.hpp"
#include <iostream>
#include <string>
#include <chrono>
#include <thread>

int main() {
    std::cout << "==========================================================" << std::endl;
    std::cout << "          🚁 SOVEREIGN SWARM MISSION COMMAND v1.0         " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Initialize orchestrator with grid_size=20, num_agents=5, num_obstacles=12
    Orchestrator orchestrator(20, 5, 12);
    orchestrator.init_mission();

    // Start Web Server on port 8080
    WebServer server(8080);
    server.start(
        [&orchestrator]() { return orchestrator.get_status_json(); },
        [&orchestrator]() { orchestrator.step_mission(); },
        [&orchestrator]() { orchestrator.init_mission(); },
        [&orchestrator]() { orchestrator.kill_carrier(); }
    );

    std::cout << "\n>>> Web Dashboard running at: http://localhost:8080 <<<" << std::endl;
    std::cout << "Open this URL in any browser to see the live simulation map!\n" << std::endl;

    std::cout << "Available CLI commands:" << std::endl;
    std::cout << "  step   - Execute a step of the simulation" << std::endl;
    std::cout << "  kill   - Trigger carrier failure (Chaos Monkey)" << std::endl;
    std::cout << "  reset  - Reset the mission" << std::endl;
    std::cout << "  exit   - Stop server and quit" << std::endl;
    std::cout << "==========================================================" << std::endl;

    std::string command;
    while (true) {
        std::cout << "sovereign> " << std::flush;
        if (!std::getline(std::cin, command)) {
            // End of stream
            std::cout << "\nEOF detected. Keeping server alive in background..." << std::endl;
            while (true) {
                std::this_thread::sleep_for(std::chrono::hours(1));
            }
            break;
        }

        if (command == "exit") {
            std::cout << "Shutting down Sovereign Swarm..." << std::endl;
            server.stop();
            break;
        } else if (command == "step") {
            orchestrator.step_mission();
            std::cout << "Stepped. Current Step: " << orchestrator.step_count << std::endl;
        } else if (command == "kill") {
            orchestrator.kill_carrier();
            std::cout << "Carrier killed." << std::endl;
        } else if (command == "reset") {
            orchestrator.init_mission();
            std::cout << "Mission reset." << std::endl;
        } else if (command.empty()) {
            continue;
        } else {
            std::cout << "Unknown command: " << command << std::endl;
            std::cout << "Commands: step, kill, reset, exit" << std::endl;
        }
    }

    return 0;
}
