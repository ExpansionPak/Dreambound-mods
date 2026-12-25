#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netinet/in.h>
#endif

// turn client (rfc 5766, udp), one relay address for everyone who can't reach us
// lives on the caller's socket, the other side just sends to the relay address

// mark on addresses that go through our relay
bool ViaTurn(const sockaddr_in& a);
void MarkTurn(sockaddr_in& a);

void TurnStart(const sockaddr_in& server, const std::string& user, const std::string& pass);
bool TurnActive();
// this socket had a relay, take a new one for the next room
bool TurnUsed();
void TurnForget();
// resends, refreshes
void TurnTick(int sock);
// our relay address, false = not yet
bool TurnAddress(sockaddr_in& out);
// let this ip through
void TurnPermit(const sockaddr_in& peer);
void TurnSend(int sock, const sockaddr_in& to, const uint8_t* data, size_t n);
// false = not from the relay. n = 0: was for us, else buf and from are the peer's
bool TurnTake(uint8_t* buf, size_t& n, sockaddr_in& from);
void TurnClose(int sock);
// over the restart into the match, same port on both sides
std::string TurnSave();
void TurnLoad(const std::string& text);
