#ifndef WEB_SERVER_HPP
#define WEB_SERVER_HPP

#include <string>
#include <functional>
#include <thread>
#include <atomic>

class WebServer {
private:
    int port;
    std::atomic<bool> is_running;
    std::thread server_thread;
    
    // Handlers
    std::function<std::string()> get_state_callback;
    std::function<void()> step_callback;
    std::function<void()> reset_callback;
    std::function<void()> kill_callback;

    void run();
    void handle_client(void* client_socket);

public:
    WebServer(int port = 8080);
    ~WebServer();

    void start(std::function<std::string()> get_state_cb,
               std::function<void()> step_cb,
               std::function<void()> reset_cb,
               std::function<void()> kill_cb);
    void stop();
};

#endif // WEB_SERVER_HPP
