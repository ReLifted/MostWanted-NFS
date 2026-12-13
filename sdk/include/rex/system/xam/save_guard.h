// ReLifted atomic save staging, integrity manifest, validation, and rollback helper.
//
// Shared by ContentManager (content_backup_root), the launcher save manager (partidas.cpp),
// and synthetic destructive regression tests (tools/relifted/test_save_protection.cpp).

#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

namespace rex::system::xam::save_guard {

inline constexpr const char* kManifestName = ".relifted_manifest.txt";

struct ValidationResult {
  bool ok = false;
  uint32_t file_count = 0;
  uint64_t total_bytes = 0;
  std::string error;
};

struct FaultInjector {
  // Optional callback invoked before writing each file (return false to simulate disk full / I/O error).
  std::function<bool(const std::filesystem::path& dst)> allow_write;
  // Optional callback invoked before committing final swap (return false to simulate crash/failure).
  std::function<bool(const std::filesystem::path& dst)> allow_commit;
};

inline uint64_t Fnv1aUpdate(uint64_t hash, const uint8_t* data, size_t len) {
  constexpr uint64_t kPrime = 1099511628211ull;
  for (size_t i = 0; i < len; ++i) {
    hash ^= uint64_t(data[i]);
    hash *= kPrime;
  }
  return hash;
}

inline bool HashFile(const std::filesystem::path& path, uint64_t& out_size, uint64_t& out_hash) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  uint64_t hash = 14695981039346656037ull;
  uint64_t total = 0;
  std::vector<uint8_t> buf(64 * 1024);
  while (in) {
    in.read(reinterpret_cast<char*>(buf.data()), std::streamsize(buf.size()));
    const std::streamsize got = in.gcount();
    if (got > 0) {
      hash = Fnv1aUpdate(hash, buf.data(), size_t(got));
      total += uint64_t(got);
    }
  }
  if (in.bad()) return false;
  out_size = total;
  out_hash = hash;
  return true;
}

inline bool FlushAndSyncFile(FILE* fp) {
  if (!fp) return false;
  if (std::fflush(fp) != 0) return false;
#if defined(_WIN32)
  return _commit(_fileno(fp)) == 0;
#else
  return fsync(fileno(fp)) == 0;
#endif
}

inline FILE* OpenFileNative(const std::filesystem::path& path, const char* mode) {
#if defined(_WIN32)
  std::wstring wmode;
  for (const char* p = mode; *p; ++p) wmode.push_back(wchar_t(*p));
  FILE* fp = nullptr;
  return _wfopen_s(&fp, path.c_str(), wmode.c_str()) == 0 ? fp : nullptr;
#else
  return std::fopen(path.c_str(), mode);
#endif
}

inline bool CopyFileSynced(const std::filesystem::path& src, const std::filesystem::path& dst,
                           const FaultInjector* fault = nullptr) {
  if (fault && fault->allow_write && !fault->allow_write(dst)) {
    return false;
  }
  FILE* in = OpenFileNative(src, "rb");
  if (!in) return false;
  FILE* out = OpenFileNative(dst, "wb");
  if (!out) {
    std::fclose(in);
    return false;
  }
  std::vector<uint8_t> buf(64 * 1024);
  bool ok = true;
  while (true) {
    const size_t n = std::fread(buf.data(), 1, buf.size(), in);
    if (n == 0) break;
    if (std::fwrite(buf.data(), 1, n, out) != n) {
      ok = false;
      break;
    }
  }
  if (std::ferror(in)) ok = false;
  std::fclose(in);
  if (ok && !FlushAndSyncFile(out)) ok = false;
  if (std::fclose(out) != 0) ok = false;
  return ok;
}

inline ValidationResult ValidateSaveDirectory(const std::filesystem::path& dir) {
  namespace fs = std::filesystem;
  ValidationResult r;
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) {
    r.error = "save directory does not exist";
    return r;
  }

  for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
    if (ec) {
      r.error = "failed iterating save directory";
      return r;
    }
    if (!entry.is_regular_file(ec)) continue;
    const auto name = entry.path().filename().string();
    if (name == kManifestName) continue;
    const uint64_t sz = entry.file_size(ec);
    if (ec || sz == 0) {
      r.error = "empty or unreadable save file: " + name;
      return r;
    }
    ++r.file_count;
    r.total_bytes += sz;
  }

  if (r.file_count == 0 || r.total_bytes == 0) {
    r.error = "save directory contains no valid data";
    return r;
  }

  // If an integrity manifest exists, verify every listed file matches exact size & FNV-1a hash.
  const fs::path manifest = dir / kManifestName;
  if (fs::is_regular_file(manifest, ec)) {
    std::ifstream mf(manifest);
    if (!mf) {
      r.error = "cannot open integrity manifest";
      return r;
    }
    std::string header;
    if (!std::getline(mf, header) || header != "RELIFTED_SAVE_MANIFEST_V1") {
      r.error = "corrupt integrity manifest header";
      return r;
    }
    uint32_t verified = 0;
    std::string line;
    while (std::getline(mf, line)) {
      if (line.empty()) continue;
      std::istringstream iss(line);
      uint64_t expected_size = 0;
      std::string expected_hex;
      if (!(iss >> expected_size >> expected_hex)) {
        r.error = "malformed manifest entry";
        return r;
      }
      std::string rel;
      std::getline(iss >> std::ws, rel);
      if (rel.empty()) {
        r.error = "missing filename in manifest";
        return r;
      }
      uint64_t actual_size = 0, actual_hash = 0;
      if (!HashFile(dir / fs::path(rel), actual_size, actual_hash)) {
        r.error = "missing file from manifest: " + rel;
        return r;
      }
      std::ostringstream oss;
      oss << std::hex << std::setw(16) << std::setfill('0') << actual_hash;
      if (actual_size != expected_size || oss.str() != expected_hex) {
        r.error = "checksum or size mismatch for: " + rel;
        return r;
      }
      ++verified;
    }
    if (verified == 0 || verified != r.file_count) {
      r.error = "manifest file count mismatch";
      return r;
    }
  }

  r.ok = true;
  return r;
}

inline bool WriteManifest(const std::filesystem::path& dir, const FaultInjector* fault = nullptr) {
  namespace fs = std::filesystem;
  const fs::path manifest = dir / kManifestName;
  if (fault && fault->allow_write && !fault->allow_write(manifest)) {
    return false;
  }
  std::ostringstream content;
  content << "RELIFTED_SAVE_MANIFEST_V1\n";
  std::error_code ec;
  uint32_t count = 0;
  for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
    if (ec) return false;
    if (!entry.is_regular_file(ec)) continue;
    if (entry.path().filename().string() == kManifestName) continue;
    uint64_t sz = 0, h = 0;
    if (!HashFile(entry.path(), sz, h)) return false;
    const std::string rel = fs::relative(entry.path(), dir, ec).generic_string();
    if (ec || rel.empty()) return false;
    content << sz << ' ' << std::hex << std::setw(16) << std::setfill('0') << h << std::dec << ' ' << rel << '\n';
    ++count;
  }
  if (count == 0) return false;

  FILE* out = OpenFileNative(manifest, "wb");
  if (!out) return false;
  const std::string bytes = content.str();
  const bool wrote = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
  const bool synced = wrote && FlushAndSyncFile(out);
  const bool closed = std::fclose(out) == 0;
  return synced && closed;
}

inline bool StageValidatedCopy(const std::filesystem::path& src, const std::filesystem::path& stage,
                               std::string& error, const FaultInjector* fault = nullptr) {
  namespace fs = std::filesystem;
  const ValidationResult src_check = ValidateSaveDirectory(src);
  if (!src_check.ok) {
    error = "source invalid: " + src_check.error;
    return false;
  }

  std::error_code ec;
  fs::remove_all(stage, ec);
  ec.clear();
  if (!fs::create_directories(stage, ec) && ec) {
    error = "cannot create staging dir: " + ec.message();
    return false;
  }

  for (const auto& entry : fs::recursive_directory_iterator(src, ec)) {
    if (ec) {
      fs::remove_all(stage, ec);
      error = "failed reading source dir";
      return false;
    }
    const fs::path rel = fs::relative(entry.path(), src, ec);
    const fs::path dst = stage / rel;
    if (entry.is_directory(ec)) {
      fs::create_directories(dst, ec);
      continue;
    }
    if (!entry.is_regular_file(ec)) continue;
    if (entry.path().filename().string() == kManifestName) continue;
    fs::create_directories(dst.parent_path(), ec);
    if (!CopyFileSynced(entry.path(), dst, fault)) {
      fs::remove_all(stage, ec);
      error = "write failed during staging: " + rel.generic_string();
      return false;
    }
  }

  if (!WriteManifest(stage, fault)) {
    fs::remove_all(stage, ec);
    error = "failed writing integrity manifest";
    return false;
  }

  const ValidationResult stage_check = ValidateSaveDirectory(stage);
  if (!stage_check.ok || stage_check.file_count != src_check.file_count ||
      stage_check.total_bytes != src_check.total_bytes) {
    fs::remove_all(stage, ec);
    error = "staged copy verification failed: " + stage_check.error;
    return false;
  }
  return true;
}

// Atomically replaces `target` with a validated copy of `src`, optionally rotating the old
// `target` into `backup` (preserving prior `backup` until swap completes, with rollback on failure).
inline bool AtomicReplaceDirectory(const std::filesystem::path& src, const std::filesystem::path& target,
                                   const std::filesystem::path& backup, std::string& error,
                                   const FaultInjector* fault = nullptr) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path stage = target.parent_path() / (target.filename().string() + ".tmp");
  const fs::path old_target = target.parent_path() / (target.filename().string() + ".old");
  const fs::path old_backup = backup.empty() ? fs::path()
                                             : backup.parent_path() / (backup.filename().string() + ".old");

  // Clean up any stale temporary dirs left by a prior interrupted run.
  fs::remove_all(stage, ec);
  fs::remove_all(old_target, ec);
  if (!old_backup.empty()) fs::remove_all(old_backup, ec);

  if (!StageValidatedCopy(src, stage, error, fault)) {
    return false;
  }

  if (fault && fault->allow_commit && !fault->allow_commit(target)) {
    fs::remove_all(stage, ec);
    error = "commit aborted before atomic swap";
    return false;
  }

  fs::create_directories(target.parent_path(), ec);
  const bool had_target = fs::exists(target, ec);
  const bool had_backup = !backup.empty() && fs::exists(backup, ec);

  if (had_target) {
    ec.clear();
    fs::rename(target, old_target, ec);
    if (ec) {
      fs::remove_all(stage, ec);
      error = "failed moving existing target aside: " + ec.message();
      return false;
    }
  }

  ec.clear();
  fs::rename(stage, target, ec);
  if (ec) {
    // Roll back original target immediately.
    std::error_code rb_ec;
    if (had_target) fs::rename(old_target, target, rb_ec);
    fs::remove_all(stage, rb_ec);
    error = "failed committing staged save: " + ec.message();
    return false;
  }

  // Rotate previous valid target into `backup` if requested.
  if (!backup.empty() && had_target) {
    if (had_backup) {
      ec.clear();
      fs::rename(backup, old_backup, ec);
    }
    ec.clear();
    fs::rename(old_target, backup, ec);
    if (ec) {
      // Restore previous backup if rotation failed.
      std::error_code rb_ec;
      if (had_backup) fs::rename(old_backup, backup, rb_ec);
      fs::remove_all(old_target, rb_ec);
    } else if (had_backup) {
      fs::remove_all(old_backup, ec);
    }
  } else if (had_target) {
    fs::remove_all(old_target, ec);
  }

  return true;
}

}  // namespace rex::system::xam::save_guard
