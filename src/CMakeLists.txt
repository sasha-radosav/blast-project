cmake_minimum_required(VERSION 3.23)
project(blast VERSION 0.0.0)

find_package(SDL3 REQUIRED)
find_package(SDL3_net REQUIRED)
find_package(SDL3_ttf REQUIRED)

add_executable(blast_gui gui.c)
target_sources(blast_gui
    PRIVATE
        packet.c
        sender.c
        receiver.c
)
target_link_libraries(blast_gui
    PRIVATE
        SDL3::SDL3
        SDL3_net::SDL3_net
        SDL3_ttf::SDL3_ttf
)

add_executable(blast_send sender_cli.c)
target_sources(blast_send
    PRIVATE
        packet.c
        sender.c
)
target_link_libraries(blast_send
    PRIVATE
        SDL3::SDL3
        SDL3_net::SDL3_net
        SDL3_ttf::SDL3_ttf
)

add_executable(blast_receive receiver_cli.c)
target_sources(blast_receive
    PRIVATE
        packet.c
        receiver.c
)
target_link_libraries(blast_receive
    PRIVATE
        SDL3::SDL3
        SDL3_net::SDL3_net
        SDL3_ttf::SDL3_ttf
)