#include "server.h"
#include <iostream>
#include <sstream>
#include <thread>
#include <algorithm>
#include <mutex>
#include <fstream>
#include <cstdlib>
#include <ctime>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define closesocket close
#define SOCKET int
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define MSG_PEEK 0x02
#endif

// Constructor

KVServer::KVServer(int port,
                   bool isLeader,
                   std::string leaderIp,
                   int leaderPort)
    : port(port),
      isLeader(isLeader),
      leaderIp(leaderIp),
      leaderPort(leaderPort),
      server_fd(-1),
      leaderSocket(-1),
      electionInProgress(false) {
    knownNodes.push_back(port); // know self
    srand(time(nullptr) + port); // Seed random with time + port for uniqueness
    resetElectionTimeout();
}

// Apply write locally

void KVServer::applyLocal(const std::string& cmd) {
    std::stringstream ss(cmd);
    std::string op, key, value;
    ss >> op >> key;

    if (op == "SET") {
        ss >> value;
        store[key] = value;
    } else if (op == "DEL") {
        store.erase(key);
    }
}

// WAL

void KVServer::appendWAL(const std::string& cmd) {
    if (!wal.is_open()) return;
    
    wal << cmd;
    if (!cmd.empty() && cmd.back() != '\n') wal << "\n";
    wal.flush();
}

void KVServer::replayWAL() {
    std::cout<<"["<<port<<"] Replaying WAL\n";
    std::ifstream in("wal_" + std::to_string(port) + ".log");
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        applyLocal(line);
    }
}

// Election Timeout

void KVServer::resetElectionTimeout() {
    // Simple timeout - 8 seconds
    electionTimeout = std::chrono::steady_clock::now() + 
                     std::chrono::milliseconds(8000);
}


// Try connect (liveness check)


bool KVServer::tryConnect(int targetPort) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return false;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(targetPort);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    // Set socket timeout
#ifdef _WIN32
    DWORD timeout = 1000; // 1 second in milliseconds
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));
#else
    timeval timeout{1, 0}; // 1 second timeout
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));
#endif

    bool isAlive = false;
    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) == 0) {
        // Send a simple ping to verify the node is responsive
        std::string ping = "PING\n";
        if (send(sock, ping.c_str(), ping.size(), 0) > 0) {
            char buf[64];
            int bytes = recv(sock, buf, sizeof(buf) - 1, 0);
            if (bytes > 0) {
                buf[bytes] = '\0';
                // Any response means the node is alive
                isAlive = true;
            }
        }
    }

    closesocket(sock);
    return isAlive;
}

// Heartbeat sender (leader only)

void KVServer::startHeartbeatSender() {
    std::thread([this]() {
        while (isLeader) {
            std::this_thread::sleep_for(std::chrono::seconds(1)); // Faster heartbeats
            auto now = std::chrono::steady_clock::now();

            for (auto it = followers.begin(); it != followers.end();) {
                send(it->sock, "HEARTBEAT\n", 10, 0);

                auto diff = std::chrono::duration_cast<std::chrono::seconds>(
                    now - it->lastAck).count();

                if (diff > 3) { // Reduced from 5 to 3 seconds for faster detection
                    std::cout << "[" << port << "] F" << it->port << " dead\n";
                    closesocket(it->sock);
                    it = followers.erase(it);
                } else ++it;
            }
            
            if (!followers.empty()) {
                std::cout << "[" << port << "] HB->" << followers.size() << "F\n";
            }
            

        }
    }).detach();
}

// Broadcast cluster membership

void KVServer::broadcastCluster() {
    std::string msg = "CLUSTER";
    for (int p : knownNodes)
        msg += " " + std::to_string(p);
    msg += "\n";

    for (auto& f : followers)
        send(f.sock, msg.c_str(), msg.size(), 0);
}

// Simple Election

void KVServer::startElection() {
    // Prevent multiple simultaneous elections
    if (isLeader || electionInProgress) {
        return;
    }
    
    electionInProgress = true;
    
    // Close any existing leader connection
    if (leaderSocket != -1) {
        closesocket(leaderSocket);
        leaderSocket = -1;
    }
    
    std::cout << "[" << port << "] Starting election\n";
    
    // Find all alive nodes
    std::vector<int> aliveNodes;
    aliveNodes.push_back(port); // We know we're alive
    
    for (int nodePort : knownNodes) {
        if (nodePort == port) continue;
        
        if (tryConnect(nodePort)) {
            aliveNodes.push_back(nodePort);
        }
    }
    
    // Sort nodes to find the lowest port (deterministic leader)
    std::sort(aliveNodes.begin(), aliveNodes.end());
    
    int newLeader = aliveNodes[0]; // Lowest port becomes leader
    
    std::cout << "[" << port << "] Alive nodes: " << aliveNodes.size() 
              << ", new leader should be: " << newLeader << "\n";
    
    if (newLeader == port) {
        // I am the lowest port, I become leader
        becomeLeader();
    } else {
        // Someone else should be leader, wait for their announcement
        std::cout << "[" << port << "] Waiting for leader " << newLeader << "\n";
        resetElectionTimeout();
    }
    
    electionInProgress = false;
}

void KVServer::becomeLeader() {
    std::cout << "[" << port << "] LEADER\n";
    
    isLeader = true;
    leaderIp.clear();
    leaderPort = -1;
    
    // Clean up follower connection if any
    if (leaderSocket != -1) {
        closesocket(leaderSocket);
        leaderSocket = -1;
    }
    
    startHeartbeatSender();
    
    // Tell other nodes I'm the new leader
    std::thread([this]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        for (int nodePort : knownNodes) {
            if (nodePort == port) continue;
            
            int sock = socket(AF_INET, SOCK_STREAM, 0);
            if (sock < 0) continue;
            
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(nodePort);
            inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
            
#ifdef _WIN32
            DWORD timeout = 1000; // 1 second in milliseconds
            setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
            setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));
#else
            timeval timeout{1, 0};
            setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
            setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (char*)&timeout, sizeof(timeout));
#endif
            
            if (connect(sock, (sockaddr*)&addr, sizeof(addr)) == 0) {
                std::string msg = "NEW_LEADER " + std::to_string(port) + "\n";
                send(sock, msg.c_str(), msg.size(), 0);
            }
            
            closesocket(sock);
        }
    }).detach();
}



// Leader receive ACKs

void KVServer::leaderFollowerRecvLoop(int sock) {
    char buf[1024];
    std::string pending;

    while (true) {
        int bytes = recv(sock, buf, sizeof(buf), 0);
        if (bytes <= 0) break;

        pending.append(buf, bytes);
        size_t pos;
        while ((pos = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, pos);
            pending.erase(0, pos + 1);

            if (line == "HEARTBEAT_ACK") {
                for (auto& f : followers)
                    if (f.sock == sock)
                        f.lastAck = std::chrono::steady_clock::now();
            }
        }
    }
}

// Connect follower to leader

void KVServer::connectToLeader() {
    // Retry connection up to 3 times
    for (int attempt = 0; attempt < 3; attempt++) {
        leaderSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (leaderSocket < 0) {
            std::cout << "[Follower] Failed to create socket, attempt " << (attempt + 1) << "\n";
            continue;
        }

        sockaddr_in leader{};
        leader.sin_family = AF_INET;
        leader.sin_port = htons(leaderPort);
        inet_pton(AF_INET, leaderIp.c_str(), &leader.sin_addr);

        if (connect(leaderSocket, (sockaddr*)&leader, sizeof(leader)) == 0) {
            std::string reg = "REGISTER " + std::to_string(port) + "\n";
            send(leaderSocket, reg.c_str(), reg.size(), 0);
            lastHeartbeat = std::chrono::steady_clock::now();
            break;
        } else {
            closesocket(leaderSocket);
            leaderSocket = -1;
            
            if (attempt < 2) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1000 * (attempt + 1)));
            }
        }
    }
    
    if (leaderSocket == -1) {
        startElection();
        return;
    }

    std::thread([this]() {
        char buf[4096];
        std::string pending;
        bool snapshotDone = false;
        std::vector<std::string> replBuf;

        while (true) {
            int bytes = recv(leaderSocket, buf, sizeof(buf), 0);
            if (bytes <= 0) break;

            pending.append(buf, bytes);
            size_t pos;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                pending.erase(0, pos + 1);

                if (line == "HEARTBEAT") {
                    lastHeartbeat = std::chrono::steady_clock::now();
                    resetElectionTimeout(); // CRITICAL: Reset election timeout on heartbeat
                    std::cout << "[" << port << "] HB\n"; 
                    send(leaderSocket, "HEARTBEAT_ACK\n", 14, 0);
                }
                else if (line.rfind("LEADER ", 0) == 0) {
                     std::stringstream ss(line);
                     std::string tag;
                     ss >> tag >> leaderIp >> leaderPort;

                     // Close current connection
                     closesocket(leaderSocket);
                     leaderSocket = -1;

                     // Small delay to let new leader stabilize
                     std::this_thread::sleep_for(std::chrono::milliseconds(500));

                     // reconnect to new leader
                     connectToLeader();
                     return;  // IMPORTANT: stop this receive thread
                    }

                else if (line.rfind("CLUSTER ", 0) == 0) {
                    std::vector<int> newNodes;
                    std::stringstream ss(line);
                    std::string tag; ss >> tag;
                    int p; while (ss >> p) newNodes.push_back(p);
                    
                    // Only update if we got a valid cluster list
                    if (!newNodes.empty()) {
                        knownNodes = newNodes;
                        std::cout << "[" << port << "] Cluster " << knownNodes.size() << "\n";
                    }
                }
                else if (line.rfind("SNAPSHOT ", 0) == 0) {
                    std::stringstream ss(line.substr(9));
                    std::string k, v; ss >> k >> v;
                    store[k] = v;
                }
                else if (line == "SNAPSHOT_DONE") {
                    snapshotDone = true;
                    for (auto& r : replBuf) applyLocal(r);
                    replBuf.clear();
                }
                else if (line.rfind("REPL ", 0) == 0) {
                    if (snapshotDone)
                        applyLocal(line.substr(5));
                    else
                        replBuf.push_back(line.substr(5));
                }
            }
        }
    }).detach();


}

// Start server

void KVServer::start() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif

    wal.open("wal_" + std::to_string(port) + ".log",
             std::ios::app | std::ios::out);
    replayWAL();

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        std::cerr << "[" << port << "] Failed to create socket\n";
        return;
    }
    
    // Allow socket reuse to prevent "Address already in use" errors
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
    
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    
    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "[" << port << "] Failed to bind socket\n";
        closesocket(server_fd);
        return;
    }
    
    if (listen(server_fd, 10) < 0) {
        std::cerr << "[" << port << "] Failed to listen on socket\n";
        closesocket(server_fd);
        return;
    }

    std::cout << "[" << port << "] Start " << (isLeader ? "L" : "F") << "\n";
    
    if (isLeader) {
        startHeartbeatSender();
    } else {
        connectToLeader();
    }
    
    // Start simple election timeout monitoring thread
    std::thread([this]() {
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            
            // Skip if we're already a leader
            if (isLeader) continue;
            
            auto now = std::chrono::steady_clock::now();
            if (now > electionTimeout) {
                auto timeSinceHeartbeat = std::chrono::duration_cast<std::chrono::seconds>(
                    now - lastHeartbeat).count();
                
                if (timeSinceHeartbeat > 10 || leaderSocket == -1) {
                    std::cout << "[" << port << "] Timeout, starting election\n";
                    startElection();
                    // Reset timeout after election
                    resetElectionTimeout();
                }
            }
        }
    }).detach();

    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        char peek[128];
        int bytes = recv(client_fd, peek, sizeof(peek) - 1, MSG_PEEK);
        if (bytes <= 0) { closesocket(client_fd); continue; }

        peek[bytes] = '\0';
        std::string msg(peek);

        if (isLeader && msg.rfind("REGISTER", 0) == 0) {
            recv(client_fd, peek, sizeof(peek), 0);
            std::stringstream ss(msg);
            std::string tag; int fport;
            ss >> tag >> fport;

            followers.push_back({client_fd, fport,
                std::chrono::steady_clock::now()});
            
            // Add to known nodes if not already present
            if (std::find(knownNodes.begin(), knownNodes.end(), fport) == knownNodes.end()) {
                knownNodes.push_back(fport);
            }

            broadcastCluster();
            std::thread(&KVServer::leaderFollowerRecvLoop,
                        this, client_fd).detach();

            for (auto& kv : store) {
                std::string snap = "SNAPSHOT " + kv.first + " " + kv.second + "\n";
                send(client_fd, snap.c_str(), snap.size(), 0);
            }
            send(client_fd, "SNAPSHOT_DONE\n", 14, 0);
            continue;
        }
        

        
        // Handle new leader announcements
        if (msg.rfind("NEW_LEADER", 0) == 0) {
            recv(client_fd, peek, sizeof(peek), 0);
            std::stringstream ss(msg);
            std::string tag;
            int leaderNodePort;
            ss >> tag >> leaderNodePort;
            
            if (!isLeader) {
                std::cout << "[" << port << "] NewL" << leaderNodePort << "\n";
                
                leaderIp = "127.0.0.1";
                leaderPort = leaderNodePort;
                
                // Close any existing connection
                if (leaderSocket != -1) {
                    closesocket(leaderSocket);
                    leaderSocket = -1;
                }
                
                // Connect to new leader
                connectToLeader();
            }
            
            closesocket(client_fd);
            continue;
        }
        
        // Handle ping requests for liveness detection
        if (msg.rfind("PING", 0) == 0) {
            recv(client_fd, peek, sizeof(peek), 0);
            std::string response = "PONG\n";
            send(client_fd, response.c_str(), response.size(), 0);
            closesocket(client_fd);
            continue;
        }

        handleClient(client_fd);
        closesocket(client_fd);
    }
}

// Client handling

void KVServer::handleClient(int client_fd) {
    char buf[4096];
    int bytes = recv(client_fd, buf, sizeof(buf), 0);
    if (bytes <= 0) return;

    std::string cmd(buf, bytes);
    std::string resp = processCommand(cmd);
    send(client_fd, resp.c_str(), resp.size(), 0);
}

// Command logic

std::string KVServer::processCommand(const std::string& cmd) {
    std::stringstream ss(cmd);
    std::string op; ss >> op;

    if (op == "GET") {
        std::string key; ss >> key;
        if (store.count(key))
            return "VALUE " + store[key] + "\n";
        return "NOT_FOUND\n";
    }

    if (op == "SET" || op == "DEL") {
        if (!isLeader) return "NOT_LEADER\n";
        appendWAL(cmd);
        applyLocal(cmd);
        replicateToFollowers(cmd);
        return "OK\n";
    }
    return "ERROR\n";
}

// Replication

void KVServer::replicateToFollowers(const std::string& cmd) {
    std::string repl = "REPL " + cmd;
    for (auto& f : followers)
        send(f.sock, repl.c_str(), repl.size(), 0);
}
