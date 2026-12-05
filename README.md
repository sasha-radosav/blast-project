# Description

This project is an implementation of the BLAST protocol, which enables fast file transfer between two endpoints over UDP (the User Datagram Protocol) by dividing files into records which can be read, sent, received, and written concurrently and asynchronously. The protocol accounts for packet loss and operates correctly under tested simulated packet loss levels of 0%, 10%, 25%, 50%, 75%, and 90%.

To ensure cross-platform compatibility, this implementation uses the **SDL3** and **SDL3_net** libraries, which provide cross-platform bindings to various C standard library functions and network APIs.

The program was built and tested on Windows with MSYS2 (UCRT64) and on an Arch-based Linux system.

# Usage

The `blast_send` and `blast_receive` executables are provided on build.

## `blast_receive`

Before a file is sent, a `blast_receive` process must be open and listening on a particular port. To do this, run:
```
blast_receive -p [port]
```

Required parameters:
- `--port`/`-p`: Specifies the port on which to listen for incoming datagrams from the Sender.

Optional parameters:
- `--packetloss`/`-pl`: Specifies a simulated packet loss percentage ranging from 0 to 100. Defaults to 0.

## `blast_send`

To send a file, a `blast_send` process must be called specifying the receiver's address and port, the port on which to listen for feedback from the receiver, and the path of the file. An example of basic usage is:
```
blast_send -p [port] -ra [receiver_address] -rp [receiver_port] -fp [path]
```

Required parameters:
- `--port`/`-p`: Specifies the port on which to listen for incoming datagrams from the Receiver.
- `--receiveraddress`/`-ra`: Specifies the address/hostname of the Receiver.
- `--receiverport`/`-rp`: Specifies the port on which the Receiver is currently open and listening.
- `--filepath`/`-fp`: Specifies the path to the file to be sent.

Optional parameters:
- `--filename`/`-fn`: Specifies the name under which the Receiver should save the file. Defaults to the filename given by the specified filepath.
- `--recordsize`/`-rs`: Specifies the maximum size in bytes for any record. Defaults to 1024.
- `--maxrecords`/`-mr`: Specifies the maximum number of records to send in a single packet. Defaults to 16.
- `--packetloss`/`-pl`: Specifies a simulated packet loss percentage ranging from 0 to 100. Defaults to 0.

# Build Instructions

To build the project on your own machine, run the following CMAKE commands from the root directory:
```
cmake -S src -B build
cmake --build build
```

You may need to install the dependencies **SDL3** and **SDL3_net**. Full installation instructions for all platforms can be found at [https://github.com/libsdl-org/SDL/blob/main/INSTALL.md].

On Windows systems with UCRT64, you can install all of the necessary dependencies with:
```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-sdl3_net
```

Similarly, on Arch-based Linux systems, the necessary dependencies can be installed with:
```
pacman -S gcc ninja cmake sdl3 sdl3_net
```
