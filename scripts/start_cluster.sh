#!/bin/bash

# Distributed KV Store Cluster Startup Script
# Usage: ./start_cluster.sh [num_nodes] [base_port]

NUM_NODES=${1:-3}
BASE_PORT=${2:-8000}

echo "Starting $NUM_NODES node cluster on ports $BASE_PORT-$((BASE_PORT + NUM_NODES - 1))"

# Clean up any existing processes
echo "Cleaning up existing processes..."
pkill -f "build/node" 2>/dev/null || true

# Clean up old WAL files if requested
read -p "Clean old WAL files? (y/N): " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    rm -f wal_*.log
    echo "Cleaned WAL files"
fi

# Build the project if needed
NODE_EXE="build/node"
CLIENT_EXE="build/client"

if [ ! -f "$NODE_EXE" ]; then
    echo "Building project..."
    if [ -f "CMakeLists.txt" ]; then
        mkdir -p build
        cd build
        cmake ..
        make
        cd ..
    else
        echo "Error: CMakeLists.txt not found. Please build the project first."
        exit 1
    fi
fi

if [ ! -f "$NODE_EXE" ]; then
    echo "Error: node executable not found after build"
    exit 1
fi

# Start nodes in background
echo "Starting nodes..."
echo "Using executable: $NODE_EXE"

for ((i=0; i<NUM_NODES; i++)); do
    PORT=$((BASE_PORT + i))
    
    if [ $i -eq 0 ]; then
        echo "Starting LEADER on port $PORT"
        $NODE_EXE $PORT leader > "node_$PORT.log" 2>&1 &
    else
        echo "Starting FOLLOWER on port $PORT"
        $NODE_EXE $PORT follower 127.0.0.1 $BASE_PORT > "node_$PORT.log" 2>&1 &
    fi
    
    NODE_PID=$!
    echo "Node $PORT started with PID $NODE_PID"
    
    # Give each node a moment to start
    sleep 2
done

echo
echo "Cluster started successfully!"
echo "Nodes running on ports: $BASE_PORT-$((BASE_PORT + NUM_NODES - 1))"
echo "Leader should be elected on port $BASE_PORT (lowest port)"
echo
echo "Log files: node_*.log"
echo "WAL files: wal_*.log"
echo
echo "To stop cluster: pkill -f 'build/node'"
echo "To test: $CLIENT_EXE 127.0.0.1 8000 \"SET A 100\""
echo "         $CLIENT_EXE 127.0.0.1 8000 \"GET A\""
echo

# Wait a moment for nodes to start
sleep 3

# Show if nodes are running
echo "Checking if nodes started..."
if pgrep -f "build/node" > /dev/null; then
    echo "Nodes appear to be running:"
    pgrep -f "build/node" | while read pid; do
        echo "  PID: $pid"
    done
else
    echo "Warning: No node processes found running"
    echo "Check the log files for errors"
fi

echo
echo "=== Recent log activity ==="
for ((i=0; i<NUM_NODES; i++)); do
    PORT=$((BASE_PORT + i))
    if [ -f "node_$PORT.log" ]; then
        echo "--- Node $PORT ---"
        tail -n 3 "node_$PORT.log" 2>/dev/null || echo "No logs yet"
    fi
done