# Distributed System based Key-Value Store

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen)](https://github.com/user/distributed_kv)
[![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey)](https://github.com/user/distributed_kv)

A distributed key-value store implementation in C++ featuring leader-follower architecture with consensus-based replication and failure recovery.

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Tech Stack](#tech-stack)
- [Installation](#installation)
- [Usage Examples](#usage-examples)
- [Configuration](#configuration)
- [Project Structure](#project-structure)
- [Testing Instructions](#testing-instructions)
- [Performance Notes](#performance-notes)
- [Scalability Considerations](#scalability-considerations)
- [Contributing](#contributing)

## Overview

This project implements a simplified distributed consensus system similar to Raft, designed for educational purposes and prototype development. The system uses deterministic leader election based on port numbers and provides strong consistency guarantees through write-ahead logging and command replication.

This architecture shares similarities with Redis, particularly Redis Sentinel's master-replica setup with automatic failover, heartbeat monitoring, and write-ahead logging for persistence.

## Features

- **Leader-Follower Architecture**: Deterministic leader election using lowest port number
- **Write-Ahead Logging (WAL)**: Persistent storage with crash recovery capabilities
- **Command Replication**: Leaders replicate SET/DEL operations to all followers
- **Heartbeat Mechanism**: Automatic failure detection and leader re-election
- **Client Interface**: Simple TCP-based protocol for GET/SET/DEL operations
- **In-Memory Storage**: Fast key-value operations with memory-based storage
- **Cross-Platform**: Supports both Windows and Linux environments

*Note: This architecture is conceptually similar to Redis master-replica setup with Redis Sentinel for high availability.*

## Tech Stack

- **Language**: C++17
- **Build System**: CMake 3.16+
- **Networking**: Native sockets (Winsock2 on Windows, POSIX on Linux)
- **Persistence**: File-based Write-Ahead Logging
- **Threading**: Standard C++ threads for concurrent operations

## Installation

### Prerequisites

- C++17 compatible compiler (GCC 7+, MSVC 2017+, Clang 5+)
- CMake 3.16 or higher
- Windows: Visual Studio Build Tools or MinGW
- Linux: build-essential package

### Windows Setup

1. **Install Prerequisites**
   - Install Visual Studio 2017 or later (Community Edition is free)
   - Or install Visual Studio Build Tools
   - Install CMake from https://cmake.org/download/

2. **Clone and Build**
   ```cmd
   git clone <repository-url>
   cd distributed_kv
   mkdir build
   cd build
   cmake ..
   cmake --build . --config Release
   ```

3. **Verify Build**
   ```cmd
   dir *.exe
   # Should show: client.exe, node.exe
   ```

### Linux Setup

1. **Install Prerequisites**
   ```bash
   # Ubuntu/Debian
   sudo apt update
   sudo apt install build-essential cmake git
   
   # CentOS/RHEL
   sudo yum groupinstall "Development Tools"
   sudo yum install cmake git
   ```

2. **Clone and Build**
   ```bash
   git clone <repository-url>
   cd distributed_kv
   mkdir build
   cd build
   cmake ..
   make
   ```

3. **Verify Build**
   ```bash
   ls -la node client
   # Should show both executables
   ```

## Usage Examples

### Starting a Cluster

**Windows:**
```cmd
# Start 3-node cluster on ports 8000-8002 (default)
scripts\start_cluster.bat

# Custom cluster size and port range
scripts\start_cluster.bat 5 9000
```

**Linux:**
```bash
# Start 3-node cluster on ports 8000-8002 (default)
./scripts/start_cluster.sh

# Custom cluster size and port range
./scripts/start_cluster.sh 5 9000
```

### Cluster Configuration Options

The startup scripts accept two optional parameters:

```bash
# Usage: start_cluster [num_nodes] [base_port]
```

**Parameters:**
- `num_nodes`: Number of nodes in the cluster (default: 3)
- `base_port`: Starting port number (default: 8000)

**Examples:**

| Command | Nodes | Ports | Description |
|---------|-------|-------|-------------|
| `scripts\start_cluster.bat` | 3 | 8000-8002 | Default 3-node cluster |
| `scripts\start_cluster.bat 5` | 5 | 8000-8004 | 5 nodes starting at port 8000 |
| `scripts\start_cluster.bat 3 9000` | 3 | 9000-9002 | 3 nodes starting at port 9000 |
| `scripts\start_cluster.bat 7 5000` | 7 | 5000-5006 | 7 nodes starting at port 5000 |

**Port Selection Guidelines:**
- Use ports above 1024 (non-privileged ports)
- Avoid common service ports (3000, 3306, 5432, 6379, etc.)
- Ensure consecutive ports are available
- Check for conflicts: `netstat -an | findstr :8000` (Windows) or `netstat -an | grep :8000` (Linux)

### Manual Node Startup

**Windows:**
```cmd
# Start leader node
build\node.exe 8000 leader

# Start follower nodes
build\node.exe 8001 follower 127.0.0.1 8000
build\node.exe 8002 follower 127.0.0.1 8000
```

**Linux:**
```bash
# Start leader node
./build/node 8000 leader

# Start follower nodes
./build/node 8001 follower 127.0.0.1 8000
./build/node 8002 follower 127.0.0.1 8000
```

### Client Operations

**Windows:**
```cmd
# Set a key-value pair
build\client.exe 127.0.0.1 8000 "SET mykey myvalue"

# Get a value
build\client.exe 127.0.0.1 8000 "GET mykey"

# Delete a key
build\client.exe 127.0.0.1 8000 "DEL mykey"
```

**Linux:**
```bash
# Set a key-value pair
./build/client 127.0.0.1 8000 "SET mykey myvalue"

# Get a value
./build/client 127.0.0.1 8000 "GET mykey"

# Delete a key
./build/client 127.0.0.1 8000 "DEL mykey"
```

### Example Session

**Windows:**
```cmd
> build\client.exe 127.0.0.1 8000 "SET user:1 john"
OK

> build\client.exe 127.0.0.1 8000 "SET user:2 jane"
OK

> build\client.exe 127.0.0.1 8000 "GET user:1"
VALUE john

> build\client.exe 127.0.0.1 8000 "GET user:3"
NOT_FOUND

> build\client.exe 127.0.0.1 8001 "SET user:3 bob"
NOT_LEADER
```

**Linux:**
```bash
$ ./build/client 127.0.0.1 8000 "SET user:1 john"
OK

$ ./build/client 127.0.0.1 8000 "SET user:2 jane"
OK

$ ./build/client 127.0.0.1 8000 "GET user:1"
VALUE john

$ ./build/client 127.0.0.1 8000 "GET user:3"
NOT_FOUND

$ ./build/client 127.0.0.1 8001 "SET user:3 bob"
NOT_LEADER
```

## Configuration

### Server Parameters

- **Port**: TCP port for client and inter-node communication
- **Role**: `leader` or `follower`
- **Leader IP/Port**: Required for follower nodes to connect to leader

### Client Parameters

- **IP Address**: Server IP (typically 127.0.0.1 for local testing)
- **Port**: Server port number
- **Command**: Quoted string containing operation (GET/SET/DEL)

### Environment Variables

Currently, no environment variables are used. Configuration is passed via command-line arguments.

## Project Structure

```
distributed_kv/
├── src/
│   ├── main.cpp              # Entry point and argument parsing
│   ├── server.cpp            # Core server implementation
│   ├── server.h              # Server class definition
│   ├── client.cpp            # Client implementation
│   └── protocol.h            # Protocol constants and enums
├── scripts/
│   ├── start_cluster.sh      # Linux cluster startup script
│   └── start_cluster.bat     # Windows cluster startup script
├── build/                    # Build output directory (generated)
│   ├── node.exe             # Server executable (Windows)
│   ├── client.exe           # Client executable (Windows)
│   └── ...                  # Other build artifacts
├── CMakeLists.txt           # Build configuration
├── .gitignore              # Git ignore rules
└── Readme.md               # This file
```

### Key Components

- **KVServer Class**: Main server implementation handling consensus, replication, and client requests
- **WAL System**: Write-ahead logging for persistence and recovery
- **Election Algorithm**: Deterministic leader selection based on lowest port
- **Heartbeat System**: Failure detection and cluster membership management

## Windows-Specific Notes

### Common Windows Issues

1. **"Connection failed" error**: Make sure Windows Firewall isn't blocking the ports
2. **Build errors**: Ensure Visual Studio Build Tools are properly installed
3. **Script execution**: If batch files don't run, try running Command Prompt as Administrator
4. **Port conflicts**: Use `netstat -an | findstr :8000` to check if ports are already in use

### Port Conflict Resolution

If you encounter port conflicts, try different port ranges:

**Check for port conflicts:**
```cmd
# Windows
netstat -an | findstr :8000
netstat -an | findstr :8001

# Linux
netstat -an | grep :8000
netstat -an | grep :8001
```

**Use alternative ports:**
```cmd
# Windows - Use ports 9000-9002 instead
scripts\start_cluster.bat 3 9000

# Linux - Use ports 9000-9002 instead
./scripts/start_cluster.sh 3 9000
```

**Common port ranges to try:**
- `5000-5010` (often available)
- `9000-9010` (commonly used for development)
- `10000-10010` (high port range, usually free)

### Windows Firewall Configuration

If you encounter connection issues, you may need to allow the application through Windows Firewall:

1. Open Windows Defender Firewall
2. Click "Allow an app or feature through Windows Defender Firewall"
3. Click "Change Settings" then "Allow another app..."
4. Browse to your `build\node.exe` and `build\client.exe`
5. Allow both "Private" and "Public" networks

### Visual Studio Setup

For the best Windows development experience:

1. Install Visual Studio Community (free)
2. During installation, select "Desktop development with C++"
3. Make sure CMake tools are included
4. Restart your computer after installation

## Testing Instructions

### Basic Functionality Test

**Windows:**
1. **Start a single leader node**
   ```cmd
   build\node.exe 8000 leader
   ```

2. **Test basic operations** (in another command prompt)
   ```cmd
   build\client.exe 127.0.0.1 8000 "SET test 123"
   build\client.exe 127.0.0.1 8000 "GET test"
   ```

**Linux:**
1. **Start a single leader node**
   ```bash
   ./build/node 8000 leader
   ```

2. **Test basic operations** (in another terminal)
   ```bash
   ./build/client 127.0.0.1 8000 "SET test 123"
   ./build/client 127.0.0.1 8000 "GET test"
   ```

### Cluster Test

**Windows:**
1. **Start cluster using script**
   ```cmd
   scripts\start_cluster.bat 3 8000
   ```

2. **Test leader operations**
   ```cmd
   build\client.exe 127.0.0.1 8000 "SET key1 value1"
   ```

3. **Test follower read operations**
   ```cmd
   build\client.exe 127.0.0.1 8001 "GET key1"
   ```

4. **Test follower write rejection**
   ```cmd
   build\client.exe 127.0.0.1 8001 "SET key2 value2"
   REM Should return NOT_LEADER
   ```

**Linux:**
1. **Start cluster using script**
   ```bash
   ./scripts/start_cluster.sh 3 8000
   ```

2. **Test leader operations**
   ```bash
   ./build/client 127.0.0.1 8000 "SET key1 value1"
   ```

3. **Test follower read operations**
   ```bash
   ./build/client 127.0.0.1 8001 "GET key1"
   ```

4. **Test follower write rejection**
   ```bash
   ./build/client 127.0.0.1 8001 "SET key2 value2"  # Should return NOT_LEADER
   ```

### Cluster Startup Commands

```bash
# Default cluster (3 nodes, ports 8000-8002)
scripts\start_cluster.bat                    # Windows
./scripts/start_cluster.sh                  # Linux

# Custom cluster size
scripts\start_cluster.bat 5                 # 5 nodes, ports 8000-8004
./scripts/start_cluster.sh 5                # 5 nodes, ports 8000-8004

# Custom port range
scripts\start_cluster.bat 3 9000            # 3 nodes, ports 9000-9002
./scripts/start_cluster.sh 3 9000           # 3 nodes, ports 9000-9002

# Large cluster on high ports
scripts\start_cluster.bat 10 10000          # 10 nodes, ports 10000-10009
./scripts/start_cluster.sh 10 10000         # 10 nodes, ports 10000-10009
```

### Client Commands

```bash
# Basic operations (replace 8000 with your leader port)
build\client.exe 127.0.0.1 8000 "SET key value"    # Windows
./build/client 127.0.0.1 8000 "SET key value"      # Linux

build\client.exe 127.0.0.1 8000 "GET key"          # Windows
./build/client 127.0.0.1 8000 "GET key"            # Linux

build\client.exe 127.0.0.1 8000 "DEL key"          # Windows
./build/client 127.0.0.1 8000 "DEL key"            # Linux
```


### Failure Recovery Test

1. **Start cluster and add data**
2. **Kill leader process**
3. **Wait for election timeout (8 seconds)**
4. **Verify new leader is elected**
5. **Test operations on new leader**

## Performance Notes

- **Heartbeat Interval**: 1 second for leader-to-follower communication
- **Election Timeout**: 8 seconds for failure detection
- **Follower Timeout**: 3 seconds for marking followers as dead
- **WAL Flush**: Synchronous writes ensure durability but may impact performance
- **Memory Usage**: In-memory storage with no size limits (suitable for testing only)

### Performance Characteristics

- **Throughput**: Limited by synchronous WAL writes and network latency
- **Latency**: Single-digit milliseconds for local operations
- **Consistency**: Strong consistency through leader-based writes
- **Availability**: System remains available as long as leader is accessible

## Scalability Considerations

### Current Limitations

- **Single Leader Bottleneck**: All writes must go through the leader
- **Memory-Only Storage**: No persistence beyond WAL files
- **No Sharding**: Single key space across entire cluster
- **Fixed Cluster Size**: No dynamic membership changes

### Scaling Recommendations

- **Read Replicas**: Allow followers to serve read requests for better read scalability
- **Partitioning**: Implement key-based sharding for horizontal scaling
- **Persistent Storage**: Add disk-based storage backend for large datasets
- **Dynamic Membership**: Support adding/removing nodes without restart
- **Async Replication**: Consider async replication for better write performance
- **External Monitoring**: Add separate monitoring service for automatic failover

### Resource Requirements

- **Memory**: ~10MB base + data size per node
- **Network**: Minimal bandwidth for heartbeats and replication
- **Disk**: WAL file growth proportional to write operations
- **CPU**: Low utilization except during elections and heavy write loads




## Related Technologies

This project demonstrates distributed systems concepts that are also found in production systems like Redis. The leader-follower architecture, write-ahead logging, and heartbeat-based failure detection are fundamental patterns used in many distributed databases and caching systems.

## Contributing

We welcome contributions! Please see our [Contributing Guidelines](CONTRIBUTING.md) for details on:

- Code style and standards
- Pull request process
- Issue reporting
- Development setup

### Quick Start for Contributors

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests for new functionality
5. Submit a pull request

## License

TODO: Add license information

---

**Note**: This is an educational implementation and should not be used in production environments without significant hardening and testing.
