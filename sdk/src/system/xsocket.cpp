/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 * @modified    ReLifted, 2026 - Offline by default + opt-in LAN-only sockets
 */

#include <cstring>

#include <rex/cvar.h>
#include <rex/kernel/xam/module.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xsocket.h>

#if REX_PLATFORM_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

REXCVAR_DEFINE_BOOL(nfsmw_lan, false, "Red",
                    "Habilitar multijugador LAN en red local (subredes privadas/loopback/broadcast). "
                    "Desactivado por defecto: modo 100% offline sin sockets del sistema operativo")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace rex::system {

bool IsLanMultiplayerEnabled() {
  return REXCVAR_GET(nfsmw_lan);
}

bool IsLanAllowedIPv4HostOrder(uint32_t ip) {
  if (ip == 0x00000000u || ip == 0xFFFFFFFFu) return true;         // INADDR_ANY / broadcast
  if ((ip & 0xFF000000u) == 0x7F000000u) return true;              // 127.0.0.0/8 loopback
  if ((ip & 0xFF000000u) == 0x0A000000u) return true;              // 10.0.0.0/8 RFC1918
  if ((ip & 0xFFF00000u) == 0xAC100000u) return true;              // 172.16.0.0/12 RFC1918
  if ((ip & 0xFFFF0000u) == 0xC0A80000u) return true;              // 192.168.0.0/16 RFC1918
  if ((ip & 0xFFFF0000u) == 0xA9FE0000u) return true;              // 169.254.0.0/16 link-local
  return false;
}

namespace {

bool IsAllowedSockAddr(const sockaddr_in* sin) {
  if (!sin || sin->sin_family != AF_INET) return false;
  const uint32_t ip_host = ntohl(sin->sin_addr.s_addr);
  return IsLanAllowedIPv4HostOrder(ip_host);
}

#if REX_PLATFORM_WIN32
using NativeSocket = SOCKET;
constexpr uint64_t kInvalidNativeSocket = uint64_t(INVALID_SOCKET);
#else
using NativeSocket = int;
constexpr uint64_t kInvalidNativeSocket = uint64_t(-1);
#endif

}  // namespace

XSocket::XSocket(KernelState* kernel_state) : XObject(kernel_state, kObjectType) {}

XSocket::XSocket(KernelState* kernel_state, uint64_t native_handle)
    : XObject(kernel_state, kObjectType), native_handle_(native_handle) {}

XSocket::~XSocket() {
  Close();
}

X_STATUS XSocket::Initialize(AddressFamily af, Type type, Protocol proto) {
  af_ = af;
  type_ = type;
  proto_ = proto;

  if (!IsLanMultiplayerEnabled()) {
    // ReLifted offline default: never allocate host OS sockets.
    native_handle_ = kInvalidNativeSocket;
    return X_STATUS_UNSUCCESSFUL;
  }

  int native_proto = int(proto);
  if (proto == X_IPPROTO_VDP) {
    // VDP is Xbox's UDP-based voice/data protocol; map to standard UDP for LAN.
    native_proto = IPPROTO_UDP;
  }

  NativeSocket s = ::socket(int(af), int(type), native_proto);
#if REX_PLATFORM_WIN32
  if (s == INVALID_SOCKET) {
    native_handle_ = kInvalidNativeSocket;
    return X_STATUS_UNSUCCESSFUL;
  }
  native_handle_ = uint64_t(s);
#else
  if (s < 0) {
    native_handle_ = kInvalidNativeSocket;
    return X_STATUS_UNSUCCESSFUL;
  }
  native_handle_ = uint64_t(s);
#endif
  return X_STATUS_SUCCESS;
}

X_STATUS XSocket::Close() {
  if (native_handle_ != kInvalidNativeSocket && native_handle_ != uint64_t(-1)) {
#if REX_PLATFORM_WIN32
    ::closesocket(static_cast<SOCKET>(native_handle_));
#else
    ::close(static_cast<int>(native_handle_));
#endif
  }
  native_handle_ = kInvalidNativeSocket;
  return X_STATUS_SUCCESS;
}

X_STATUS XSocket::SetOption(uint32_t level, uint32_t optname, void* optval_ptr, uint32_t optlen) {
  if (level == 0xFFFF && (optname == 0x5801 || optname == 0x5802)) {
    // SO_MARKINSECURE / SO_PRIVATE
    secure_ = false;
    return X_STATUS_SUCCESS;
  }
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket) {
    return X_STATUS_UNSUCCESSFUL;
  }
  if (!optval_ptr || optlen == 0) {
    return X_STATUS_INVALID_PARAMETER;
  }

  int native_level = int(level);
  int native_opt = int(optname);
  if (level == 0xFFFF) {
    native_level = SOL_SOCKET;
    if (optname == 0x0020) {
      native_opt = SO_BROADCAST;
      broadcast_socket_ = true;
    } else if (optname == 0x0004) {
      native_opt = SO_REUSEADDR;
    } else if (optname == 0x1001) {
      native_opt = SO_SNDBUF;
    } else if (optname == 0x1002) {
      native_opt = SO_RCVBUF;
    }
  } else if (level == 6 && optname == 1) {
    native_level = IPPROTO_TCP;
    native_opt = TCP_NODELAY;
  }

  uint32_t val32 = 0;
  const char* opt_data = reinterpret_cast<const char*>(optval_ptr);
  int opt_size = int(optlen);
  if (optlen == 4) {
    val32 = rex::memory::load_and_swap<uint32_t>(optval_ptr);
    opt_data = reinterpret_cast<const char*>(&val32);
  }
  const int ret = ::setsockopt(static_cast<NativeSocket>(native_handle_), native_level, native_opt,
                               opt_data, opt_size);
  return ret == 0 ? X_STATUS_SUCCESS : X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::IOControl(uint32_t cmd, uint8_t* arg_ptr) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !arg_ptr) {
    return X_STATUS_UNSUCCESSFUL;
  }
#if REX_PLATFORM_WIN32
  u_long arg = rex::memory::load_and_swap<uint32_t>(arg_ptr);
  const int ret = ::ioctlsocket(static_cast<SOCKET>(native_handle_), static_cast<long>(cmd), &arg);
  if (ret != 0) return X_STATUS_UNSUCCESSFUL;
  rex::memory::store_and_swap<uint32_t>(arg_ptr, static_cast<uint32_t>(arg));
  return X_STATUS_SUCCESS;
#else
  uint32_t arg = rex::memory::load_and_swap<uint32_t>(arg_ptr);
  if (cmd == 0x8004667Eu) {  // FIONBIO
    int flags = ::fcntl(static_cast<int>(native_handle_), F_GETFL, 0);
    if (flags < 0) return X_STATUS_UNSUCCESSFUL;
    flags = arg ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
    if (::fcntl(static_cast<int>(native_handle_), F_SETFL, flags) != 0) return X_STATUS_UNSUCCESSFUL;
    return X_STATUS_SUCCESS;
  }
  return X_STATUS_UNSUCCESSFUL;
#endif
}

X_STATUS XSocket::Connect(N_XSOCKADDR* name, int name_len) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !name ||
      name_len < int(sizeof(sockaddr_in))) {
    return X_STATUS_UNSUCCESSFUL;
  }
  sockaddr_in sin{};
  std::memcpy(&sin, name, sizeof(sockaddr_in));
  if (!IsAllowedSockAddr(&sin)) {
    REXLOG_WARN("[lan] blocked non-LAN connect attempt to {:08X}", ntohl(sin.sin_addr.s_addr));
    return X_STATUS_ACCESS_DENIED;
  }
  const int ret = ::connect(static_cast<NativeSocket>(native_handle_),
                            reinterpret_cast<const sockaddr*>(&sin), sizeof(sin));
  return ret == 0 ? X_STATUS_SUCCESS : X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::Bind(N_XSOCKADDR_IN* name, int name_len) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !name ||
      name_len < int(sizeof(sockaddr_in))) {
    return X_STATUS_UNSUCCESSFUL;
  }
  sockaddr_in sin{};
  sin.sin_family = AF_INET;
  sin.sin_port = htons(uint16_t(name->sin_port));
  sin.sin_addr.s_addr = htonl(uint32_t(name->sin_addr));
  if (!IsAllowedSockAddr(&sin)) {
    return X_STATUS_ACCESS_DENIED;
  }
  const int ret = ::bind(static_cast<NativeSocket>(native_handle_),
                         reinterpret_cast<const sockaddr*>(&sin), sizeof(sin));
  if (ret != 0) return X_STATUS_UNSUCCESSFUL;
  bound_ = true;
  bound_port_ = uint16_t(name->sin_port);
  return X_STATUS_SUCCESS;
}

X_STATUS XSocket::Listen(int backlog) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket) {
    return X_STATUS_UNSUCCESSFUL;
  }
  return ::listen(static_cast<NativeSocket>(native_handle_), backlog) == 0 ? X_STATUS_SUCCESS
                                                                          : X_STATUS_UNSUCCESSFUL;
}

object_ref<XSocket> XSocket::Accept(N_XSOCKADDR* name, int* name_len) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket) {
    if (name && name_len && *name_len > 0) {
      std::memset(name, 0, *name_len);
      *name_len = 0;
    }
    return nullptr;
  }
  sockaddr_in sin{};
  socklen_t slen = sizeof(sin);
  NativeSocket client =
      ::accept(static_cast<NativeSocket>(native_handle_), reinterpret_cast<sockaddr*>(&sin), &slen);
#if REX_PLATFORM_WIN32
  if (client == INVALID_SOCKET) return nullptr;
#else
  if (client < 0) return nullptr;
#endif
  if (!IsAllowedSockAddr(&sin)) {
#if REX_PLATFORM_WIN32
    ::closesocket(client);
#else
    ::close(client);
#endif
    return nullptr;
  }
  if (name && name_len && *name_len >= int(sizeof(sockaddr_in))) {
    std::memcpy(name, &sin, sizeof(sockaddr_in));
    *name_len = int(sizeof(sockaddr_in));
  }
  return object_ref<XSocket>(new XSocket(kernel_state(), uint64_t(client)));
}

int XSocket::Shutdown(int how) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket) {
    return -1;
  }
  return ::shutdown(static_cast<NativeSocket>(native_handle_), how);
}

int XSocket::Recv(uint8_t* buf, uint32_t buf_len, uint32_t flags) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !buf) {
    return -1;
  }
  return ::recv(static_cast<NativeSocket>(native_handle_), reinterpret_cast<char*>(buf),
                int(buf_len), int(flags));
}

int XSocket::RecvFrom(uint8_t* buf, uint32_t buf_len, uint32_t flags, N_XSOCKADDR_IN* from,
                      uint32_t* from_len) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !buf) {
    if (from_len) *from_len = 0;
    return -1;
  }
  sockaddr_in sin{};
  socklen_t slen = sizeof(sin);
  const int ret = ::recvfrom(static_cast<NativeSocket>(native_handle_),
                             reinterpret_cast<char*>(buf), int(buf_len), int(flags),
                             reinterpret_cast<sockaddr*>(&sin), &slen);
  if (ret >= 0 && from) {
    from->sin_family = sin.sin_family;
    from->sin_port = ntohs(sin.sin_port);
    from->sin_addr = ntohl(sin.sin_addr.s_addr);
    if (from_len) *from_len = sizeof(XSOCKADDR_IN);
  }
  return ret;
}

int XSocket::Send(const uint8_t* buf, uint32_t buf_len, uint32_t flags) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !buf) {
    return -1;
  }
  return ::send(static_cast<NativeSocket>(native_handle_), reinterpret_cast<const char*>(buf),
                int(buf_len), int(flags));
}

int XSocket::SendTo(uint8_t* buf, uint32_t buf_len, uint32_t flags, N_XSOCKADDR_IN* to,
                    uint32_t to_len) {
  if (!IsLanMultiplayerEnabled() || native_handle_ == kInvalidNativeSocket || !buf || !to ||
      to_len < sizeof(XSOCKADDR_IN)) {
    return -1;
  }
  sockaddr_in sin{};
  sin.sin_family = AF_INET;
  sin.sin_port = htons(uint16_t(to->sin_port));
  sin.sin_addr.s_addr = htonl(uint32_t(to->sin_addr));
  if (!IsAllowedSockAddr(&sin)) {
    REXLOG_WARN("[lan] blocked non-LAN UDP SendTo {:08X}:{}", ntohl(sin.sin_addr.s_addr),
                ntohs(sin.sin_port));
    return -1;
  }
  return ::sendto(static_cast<NativeSocket>(native_handle_), reinterpret_cast<const char*>(buf),
                  int(buf_len), int(flags), reinterpret_cast<const sockaddr*>(&sin), sizeof(sin));
}

bool XSocket::QueuePacket(uint32_t src_ip, uint16_t src_port, const uint8_t* buf, size_t len) {
  packet* pkt = reinterpret_cast<packet*>(new uint8_t[sizeof(packet) + len]);
  pkt->src_ip = src_ip;
  pkt->src_port = src_port;

  pkt->data_len = (uint16_t)len;
  std::memcpy(pkt->data, buf, len);

  std::lock_guard<std::mutex> lock(incoming_packet_mutex_);
  incoming_packets_.push((uint8_t*)pkt);

  return true;
}

}  // namespace rex::system
