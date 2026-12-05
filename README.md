# Overview

This project is an implementation of the BLAST protocol, which enables fast file transfer between two endpoints over UDP (the User Datagram Protocol) by dividing files into records which can be read, sent, received, and written concurrently and asynchronously.

To ensure cross-platform compatibility, this implementation uses the **SDL3** and **SDL3_net** libraries, which provide cross-platform bindings to various C standard library functions and network APIs.

The program was built and tested on Windows with MSYS2 (UCRT64) and on an Arch-based Linux system.

## BLAST Protocol

The exact function of the BLAST protocol is as follows:
- The Sender sends a `FILE_HDR` packet to the Receiver, specifying various necessary parameters of the transmission. This includes:
  - The size of the file, in bytes.
  - The name of the file.
  - The size of records, in bytes.
  - The maximum number of records in a single packet.
- The Receiver sends a `FILE_HDR_ACK` packet to the Sender, acknowledging that the `FILE_HDR` packet was received without issue.
- Until `FILE_HDR_ACK` is heard by the Sender, it re-sends the previous `FILE_HDR` packet and awaits the Receiver's response.
- Once `FILE_HDR_ACK` is heard by the Sender, it begins sending as many `BLAST` packets as it can. These contain the file data in small divisions of agreed-upon size known as records.
- Once the Sender has sent all the `BLAST` packets (in other words, sent all file data) once, it sends an `IS_BLAST_OVER` packet specifying the number of packets the Receiver should have received.
- The Receiver sends a `REC_MISS` packet, specifying which ranges of records were not received by the Sender. If all records have been successfully received, the `REC_MISS` is sent with a `records_count` of 0 and an empty list of missed record ranges.
- Until `REC_MISS` is heard by the Sender, it re-sends the previous `IS_BLAST_OVER` packet.
- Once `REC_MISS` is heard by the Sender, it goes back and sends all of the missing records through new `BLAST` packets.
- If the `REC_MISS` received is empty, the Sender sends a `DISCONNECT` packet to confirm to the Receiver that it is closing.
- When the Receiver received `DISCONNECT`, it closes. Otherwise, it closes after a timeout while listening for any possible extra packets from the Sender.

The above list was derived from (and can be used to fully reconstruct) two Finite State Machines, one for the Sender and one for the Receiver, which outline every possible outcome.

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

# Use Instructions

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

# Test Results

To verify the functionality of the program, I tested the transmission of a 216,155,827-byte PDF file (it was one of the largest but not exaggeratedly large files I had available on my machine), at varying simulated packet loss levels, with a record size of 1024 bytes and a maximum of 16 records per BLAST packet. This results in 211,090 records required for the file.

I recorded the number of packets lost (as in, those whose send was not successfully received by the receiver and thus reported as missing), and the elapsed time over the BLAST packet loop. The results are recorded in the below table:
| Packet Loss | Time (ms) | Records Lost | Total Records Sent (Records Lost + #Records) | Record Throughput (#Records / Total Records Sent)
| --- | --- | --- | --- | --- |
| 0% | 4514 | 0 | 211090 | 100.0% |
| 10% | 5982 | 48800 | 259890 | 81.2% |
| 20% | 9148 | 118992 | 330082 | 64.0% |
| 30% | 13496 | 215728 | 426818 | 49.5% |
| 40% | 16980 | 366946 | 578036 | 36.5% |
| 50% | 40595 | 624096 | 835186 | 25.3% |
| 60% | 69691 | 1076976 | 1288066 | 16.4% |
| 70% | 232452 | 2023194 | 22342284 | 0.01% |

In each trial, the received file was checked for errors and was determined to be identical to the original file sent.

While throughput rates decrease relatively consistently from packet loss rates of 0% - 60%, from 70% onwards the decrease in throughput and increase in runtime is exponential. An 80% packet loss trial was attempted and lasted over 10 minutes.

We observe that at high packet loss rates, the protocol tends to get stuck for long periods of time at near-completion. The reason for this is that, when there are few packets left to send, the Sender spends the vast majority of its time waiting for the `REC_MISS` packet from the Receiver and re-sending the `IS_BLAST_OVER` packet. For a successful transfer with one `BLAST` packet, one `IS_BLAST_OVER` packet, and one `REC_MISS` packet, the probability of success is $(1 - p_l)^3$. For 70%, for instance, this becomes $\(30\%\)^3$, which is roughly 2.7%.
