#include "server.h"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage:\n";
        std::cout << " leader  : node <port> leader\n";
        std::cout << " follower: node <port> follower <leader_ip> <leader_port>\n";
        return 1;
    }

    int port = std::stoi(argv[1]);
    std::string role = argv[2];

    if (role == "leader") {
        KVServer server(port, true, "", -1);
        server.start();
    } else {
        KVServer server(
            port,
            false,
            argv[3],
            std::stoi(argv[4])
        );
        server.start();
    }
}
