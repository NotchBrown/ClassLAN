# ClassLAN

A local area network screen broadcasting and classroom management system designed for computer classrooms.

## Project Overview

ClassLAN is a local area network system for computer classroom instruction, supporting screen broadcasting, student management, and classroom control from the teacher’s side. The system is developed using C++/Qt and consists of two applications: Teacher and Student.

## Features

### Teacher Side (Teacher)
- **Classroom Management**: Create and manage classes and students
- **Remote Control**: Start/end class sessions and remotely control student screens
- **Student Monitoring**: View student screens in thumbnail or list view
- **Hand Raise Management**: View student hand-raise status and clear all with one click
- **Student Removal**: Remove students who violate classroom rules
- **Database Management**: Support for multi-class databases with CSV import/export

### Student Side (Student)
- **Class Join**: Connect to the teacher’s server using a password
- **Check-in Verification**: Two-step authentication (password + check-in)
- **Screen Broadcasting**: Receive the teacher’s screen broadcast
- **Hand Raise**: Raise hand to ask questions during class
- **Chat**: Communicate with the teacher via text messaging

## System Architecture

```
├── Student/              # Student application
│   ├── inc/             # Header files
│   │   └── widget/      # UI components
│   └── src/             # Source files
│       └── widget/      # UI implementations
│
├── Teacher/             # Teacher application
│   ├── inc/             # Header files
│   │   ├── server/      # Server
│   │   ├── service/     # Business services
│   │   └── widget/      # UI components
│   └── src/             # Source files
│       ├── server/      # Server implementation
│       ├── service/     # Business service implementation
│       └── widget/      # UI implementation
│
└── llm-memory/          # Design documents
    ├── chat_protocol.md
    ├── comm_stat_machine.md
    ├── hand_protocol.md
    └── two_step_auth.md
```

## Message Protocol

The system uses JSON format for network communication, supporting the following message types:

- `AUTH_REQUEST` / `AUTH_RESPONSE` - Password authentication
- `SIGN_IN_REQUEST` / `SIGN_IN_RESPONSE` - Check-in verification
- `HEARTBEAT` - Heartbeat keep-alive
- `DISCONNECT` - Disconnect

For detailed protocol specifications, refer to the design documents in the `llm-memory/` directory.

## Build Requirements

- Qt 5.15+
- CMake 3.16+
- C++17-compatible compiler

## Build Instructions

### Linux/macOS

```bash
# Build Teacher side
cd Teacher
mkdir build && cd build
cmake .. && make

# Build Student side
cd Student
mkdir build && cd build
cmake .. && make
```

### Windows

```powershell
.\script\build.ps1
```

## Usage Instructions

### Starting the Teacher Side

1. Launch the Teacher application
2. Open "Class Management" and add class and student data
3. Click "Start Class" and set the port and password
4. Once students connect, you can view their screens and exert control

### Starting the Student Side

1. Launch the Student application
2. Enter the teacher’s IP address and port
3. Enter the password for authentication
4. Complete the check-in process after successful authentication
5. Begin receiving the teacher’s screen broadcast

## License

This project is intended solely for educational and communication purposes. Do not use it for commercial purposes.