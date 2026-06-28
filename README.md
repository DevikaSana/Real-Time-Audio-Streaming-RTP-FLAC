# Real-Time Audio Streaming over RTP Using FLAC Compression in C++

A real-time audio streaming system developed in **C++** using **JRTPLIB3**, **FLAC**, and **ALSA** on **RHEL 8 Linux**.

The project demonstrates how audio can be streamed over a network using the **Real-Time Transport Protocol (RTP)** while introducing **FLAC lossless compression** to reduce bandwidth without sacrificing audio quality.

---

## Project Overview

The project is divided into three independent modules:

- **Sender** – Reads a WAV file and converts it into PCM frames.
- **Client** – Compresses PCM frames using FLAC and streams them over RTP.
- **Server** – Receives RTP packets, decodes the FLAC data back into PCM, and plays the audio using ALSA.

---

## System Architecture

```
WAV File
    │
    ▼
Read WAV Header
    │
    ▼
PCM Frames
    │
    ▼
FLAC Encoding
    │
    ▼
RTP Transmission
    │
    ▼
FLAC Decoding
    │
    ▼
PCM Audio
    │
    ▼
ALSA Playback
```

---

## Project Structure

```
Real-Time-Audio-Streaming-RTP-FLAC/
│
├── sender/
│   └── splitter.cpp
│
├── client/
│   └── client.cpp
│
├── server/
│   └── server.cpp
│
├── sample_audio/
│
├── README.md
├── LICENSE
└── .gitignore
```

---

## Features

- Real-time audio streaming using RTP
- Lossless FLAC compression
- PCM frame-based processing
- ALSA audio playback
- Modular client-server architecture
- Built using modern C++

---

## Libraries Used

- JRTPLIB3
- FLAC
- ALSA (Advanced Linux Sound Architecture)

---

## Development Environment

- Operating System: RHEL 8 Linux
- Programming Language: C++
- Compiler: g++
- Audio Format: WAV (PCM 16-bit)
- Audio Playback: ALSA
- Compression: FLAC
- Transport Protocol: RTP

---

## Compilation

### Sender

```bash
g++ splitter.cpp -o splitter
```

### Client

```bash
g++ client.cpp -o client -lFLAC -ljrtp
```

### Server

```bash
g++ server.cpp -o server -lFLAC -ljrtp -lasound
```

---

## Running the Project

Start the server:

```bash
./server <port>
```

Run the client:

```bash
./client <server_ip> <port>
```

Generate PCM frames using the sender module before streaming.

---

## Future Improvements

- Support arbitrary WAV formats
- Automatic configuration from WAV header
- RTP packet sequencing improvements
- Jitter buffer implementation
- Packet loss recovery
- RTCP support
- Performance optimization
- Cross-platform support

---

## Author

**Devika Sana**

B.Tech Computer Science Engineering

Project developed for learning and implementing real-time audio streaming using RTP, FLAC compression, and ALSA on Linux.
