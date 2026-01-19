# Qt Client-Server System

Distributed application consisting of a Qt-based GUI client, a TCP server, and a shared dynamic library (DLL) containing core business logic.

## Components

### Client
- Qt Widgets GUI
- Sends requests to the server over TCP
- Displays calculation results

### Server
- TCP server implemented with Qt
- Handles multiple clients
- Delegates computations to a shared DLL

### Core Library (DLL)
- Implements domain logic and calculations
- Used by the server
- Designed for reuse and separation of concerns

## Technologies
- C++
- Qt (Widgets, Network)
- TCP/IP
- Dynamic Libraries (DLL)

## Purpose
Coursework project demonstrating client-server architecture, modular design, and separation of responsibilities.
