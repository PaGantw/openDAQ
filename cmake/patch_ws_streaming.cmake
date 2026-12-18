# Patch for the ws-streaming library (LT streaming client), run by FetchContent in the library's source folder.
#
# Asks the OS for an 8 MB TCP receive buffer on every connection. Without it Windows uses a small default
# buffer, and a short stall of the reading thread (for example while four 40 kS/s channels are shown and
# recorded) lets the device drop a few packets. Measured with an HBK BMX60: about 75 % fewer missing samples.
set(PEER_CPP "${CMAKE_CURRENT_SOURCE_DIR}/src/detail/peer.cpp")
file(READ "${PEER_CPP}" CONTENT)
if (CONTENT MATCHES "DAQ Studio: larger receive buffer")
    return()
endif()
string(REPLACE
    "set_send_buffer_size(tx_buffer_size);\n}"
    "set_send_buffer_size(tx_buffer_size);\n\n    // DAQ Studio: larger receive buffer\n    boost::system::error_code rcv_ec;\n    _socket.set_option(boost::asio::socket_base::receive_buffer_size{8 * 1024 * 1024}, rcv_ec);\n}"
    NEW_CONTENT "${CONTENT}")
if (NEW_CONTENT STREQUAL CONTENT)
    string(REPLACE "\r\n" "\n" CONTENT "${CONTENT}")
    string(REPLACE
        "set_send_buffer_size(tx_buffer_size);\n}"
        "set_send_buffer_size(tx_buffer_size);\n\n    // DAQ Studio: larger receive buffer\n    boost::system::error_code rcv_ec;\n    _socket.set_option(boost::asio::socket_base::receive_buffer_size{8 * 1024 * 1024}, rcv_ec);\n}"
        NEW_CONTENT "${CONTENT}")
endif()
if (NEW_CONTENT STREQUAL CONTENT)
    message(FATAL_ERROR "ws-streaming patch: expected code not found in ${PEER_CPP}")
endif()
file(WRITE "${PEER_CPP}" "${NEW_CONTENT}")
