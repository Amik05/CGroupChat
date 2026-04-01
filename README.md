# Group Chat Server with Fuzzer Clients

This project involves developing a **TCP-based Group Chat Server** and a corresponding **Fuzzing Client** in C. The system is designed to handle multiple concurrent connections, ensure total message ordering, and implement a graceful shutdown using a simplified Two-Phase Commit protocol.

---

## System Architecture

The project is built to run within a **dockerized Linux container** using the following core components:

* **Server:** A central relay that binds to all available interfaces and manages client communication.
* **Clients:** Automated "fuzzers" that generate random traffic and log server responses.
* **Network Layer:** Uses `AF_INET` (IPv4) and TCP sockets.

---

## Messaging Protocol

The protocol is binary-efficient and relies on a specific byte-structure for all transmissions.

### Message Structure
| Field | Size | Type | Description |
| :--- | :--- | :--- | :--- |
| **Type** | 1 Byte | `uint8_t` | `0` = Chat Message; `1` = End of Execution |
| **IP Address** | 4 Bytes | `uint32_t` | Sender's IP (Included by Server relay only) |
| **Port** | 2 Bytes | `uint16_t` | Sender's Port (Included by Server relay only) |
| **Payload** | Variable | `char[]` | The actual chat content |
| **Delimiter** | 1 Byte | `char` | Newline `\n` marking the end of the message |

> **Note:** The IP and Port are sent as raw numbers, not strings. Because these numbers can contain the byte value for `\n`, the parser must be robust enough to handle the fixed-length header before looking for the delimiter.

---

## Main Features

### 1. Total Message Ordering
The server guarantees that:
1.  All messages sent by a specific client are received by others in the order they were sent.
2.  **Every** client receives the global stream of messages in the exact same sequence.

### 2. Automated Fuzzing
Clients do not take manual input. Instead:
* They use `getentropy()` to generate high-entropy random bytes.
* Random bytes are converted to Hex strings using a `convert()` utility.
* Each client sends a user-defined number of messages before initiating shutdown.

### 3. Two-Phase Commit (2PC) Termination
To prevent "hanging" connections or data loss during shutdown:
* **Step 1:** Clients send a **Type 1** message when they finish their quota.
* **Step 2:** The Server tracks these signals. Once *all* expected clients have sent Type 1, the Server broadcasts a global **Type 1** message.
* **Step 3:** Clients and Server terminate only after this handshake is complete.

---

## Execution Guide

### Build
The project uses `CMake` and requires a specific directory structure (`src/`, `include/`).
```bash
mkdir build && cd build
cmake ..
make
```

### Run Server
```bash
# Usage: ./server <port> <expected_clients>
./server 8080 10
```

### Run Client
```bash
# Usage: ./client <IP> <port> <num_messages> <log_path>
./client 127.0.0.1 8080 100 client_log.txt
```

---

## Testing
Testing is performed using the provided `server-tester` and `client-tester` binaries.
* **Environment:** Ensure you are using the correct architecture binary (`.amd64` or `.arm64`) for your Docker container.
* **Logging:** Use `LOG_LEVEL=0` to see detailed packet-level information during debugging.
