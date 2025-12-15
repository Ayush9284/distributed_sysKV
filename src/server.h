#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <chrono>
#include <mutex>
#include <fstream>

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
#endif

struct FollowerInfo {
    int sock;
    int port;
    std::chrono::steady_clock::time_point lastAck;
};



class KVServer {
public:
    KVServer(int port,
             bool isLeader,
             std::string leaderIp,
             int leaderPort);

    void start();

private:
    // core state
    int port;
    bool isLeader;
    std::string leaderIp;
    int leaderPort;

    int server_fd;
    int leaderSocket;
    
    // Simple election state
    std::chrono::steady_clock::time_point electionTimeout;
    bool electionInProgress;
    
   //WAL
    std::ofstream wal;
    void appendWAL(const std::string& cmd);
    void replayWAL();

    std::vector<int> knownNodes;  // ports of known nodes

    std::unordered_map<std::string, std::string> store;
    std::vector<FollowerInfo> followers;

    std::chrono::steady_clock::time_point lastHeartbeat;

    // helpers
    void applyLocal(const std::string& cmd);
    void handleClient(int client_fd);
    std::string processCommand(const std::string& cmd);

    // replication
    void replicateToFollowers(const std::string& cmd);

    // heartbeat / leader
    void startHeartbeatSender();
    void leaderFollowerRecvLoop(int sock);

    // follower
    void connectToLeader();

    // election (Simple deterministic)
    void startElection();
    void becomeLeader();
    void resetElectionTimeout();
    bool tryConnect(int port);

    // cluster management
    void broadcastCluster();
};
