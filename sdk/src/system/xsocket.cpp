/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 * @modified    ReLifted, 2026 - Offline isolation (no host OS sockets)
 */

#include <cstring>

#include <rex/kernel/xam/module.h>
#include <rex/platform.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xsocket.h>

namespace rex::system {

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
  // ReLifted offline build: never allocate host OS sockets.
  native_handle_ = uint64_t(-1);
  return X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::Close() {
  native_handle_ = uint64_t(-1);
  return X_STATUS_SUCCESS;
}

X_STATUS XSocket::SetOption(uint32_t level, uint32_t optname, void* optval_ptr, uint32_t optlen) {
  (void)optval_ptr;
  (void)optlen;
  if (level == 0xFFFF && (optname == 0x5801 || optname == 0x5802)) {
    secure_ = false;
    return X_STATUS_SUCCESS;
  }
  return X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::IOControl(uint32_t cmd, uint8_t* arg_ptr) {
  (void)cmd;
  (void)arg_ptr;
  return X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::Connect(N_XSOCKADDR* name, int name_len) {
  (void)name;
  (void)name_len;
  return X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::Bind(N_XSOCKADDR_IN* name, int name_len) {
  (void)name;
  (void)name_len;
  return X_STATUS_UNSUCCESSFUL;
}

X_STATUS XSocket::Listen(int backlog) {
  (void)backlog;
  return X_STATUS_UNSUCCESSFUL;
}

object_ref<XSocket> XSocket::Accept(N_XSOCKADDR* name, int* name_len) {
  if (name && name_len && *name_len > 0) {
    std::memset(name, 0, *name_len);
    *name_len = 0;
  }
  return nullptr;
}

int XSocket::Shutdown(int how) {
  (void)how;
  return -1;
}

int XSocket::Recv(uint8_t* buf, uint32_t buf_len, uint32_t flags) {
  (void)buf;
  (void)buf_len;
  (void)flags;
  return -1;
}

int XSocket::RecvFrom(uint8_t* buf, uint32_t buf_len, uint32_t flags, N_XSOCKADDR_IN* from,
                      uint32_t* from_len) {
  (void)buf;
  (void)buf_len;
  (void)flags;
  (void)from;
  if (from_len) {
    *from_len = 0;
  }
  return -1;
}

int XSocket::Send(const uint8_t* buf, uint32_t buf_len, uint32_t flags) {
  (void)buf;
  (void)buf_len;
  (void)flags;
  return -1;
}

int XSocket::SendTo(uint8_t* buf, uint32_t buf_len, uint32_t flags, N_XSOCKADDR_IN* to,
                    uint32_t to_len) {
  (void)buf;
  (void)buf_len;
  (void)flags;
  (void)to;
  (void)to_len;
  return -1;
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
