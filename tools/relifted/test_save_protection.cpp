// ReLifted synthetic destructive test suite for atomic save protection (M3.3).
// Runs exclusively on disposable temporary directories; never touches real saves.

#include <rex/system/xam/save_guard.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
namespace sg = rex::system::xam::save_guard;

namespace {

void Require(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    std::exit(1);
  }
}

void WriteBytes(const fs::path& p, const std::string& content) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(content.data(), std::streamsize(content.size()));
  Require(bool(out), "WriteBytes failed");
}

std::string ReadBytes(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  Require(bool(in), "ReadBytes open failed");
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path root = (argc > 1) ? fs::path(argv[1]) : (fs::temp_directory_path() / "relifted-save-guard-test");
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root);

  const fs::path live = root / "live_profile";
  const fs::path actual = root / "backups" / "Player1" / "actual";
  const fs::path anterior = root / "backups" / "Player1" / "anterior";
  std::string err;

  // 1. Initial valid save -> creates verified `actual` with manifest
  WriteBytes(live / "career.sav", "PROFILE_V1_MONEY_50000_BMW_M3");
  Require(sg::AtomicReplaceDirectory(live, actual, anterior, err), "1. initial save failed");
  Require(sg::ValidateSaveDirectory(actual).ok, "1. actual should be valid");
  Require(ReadBytes(actual / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "1. payload mismatch");
  Require(!fs::exists(anterior), "1. anterior should not exist yet");
  std::printf("  [PASS] 1. Initial atomic save + FNV-1a manifest verified\n");

  // 2. Second valid save -> rotates V1 to `anterior` and writes V2 to `actual`
  WriteBytes(live / "career.sav", "PROFILE_V2_MONEY_85000_BLACKLIST_14");
  Require(sg::AtomicReplaceDirectory(live, actual, anterior, err), "2. second save failed");
  Require(sg::ValidateSaveDirectory(actual).ok, "2. actual V2 valid");
  Require(sg::ValidateSaveDirectory(anterior).ok, "2. anterior V1 valid");
  Require(ReadBytes(actual / "career.sav") == "PROFILE_V2_MONEY_85000_BLACKLIST_14", "2. actual V2 payload");
  Require(ReadBytes(anterior / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "2. anterior V1 payload");
  std::printf("  [PASS] 2. Save rotation (actual -> anterior) verified\n");

  // 3. Corrupted / 0-byte truncated save rejected; `actual` (V2) and `anterior` (V1) preserved!
  const fs::path corrupt_src = root / "corrupt_empty";
  WriteBytes(corrupt_src / "career.sav", "");
  Require(!sg::AtomicReplaceDirectory(corrupt_src, actual, anterior, err), "3. empty save MUST fail");
  Require(ReadBytes(actual / "career.sav") == "PROFILE_V2_MONEY_85000_BLACKLIST_14", "3. actual preserved");
  Require(ReadBytes(anterior / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "3. anterior preserved");
  std::printf("  [PASS] 3. Truncated 0-byte save rejected; backups untouched (%s)\n", err.c_str());

  // 4. Simulated disk full during staging write -> rolls back, leaves `actual` & `anterior` untouched!
  WriteBytes(live / "career.sav", "PROFILE_V3_DISK_FULL_ATTEMPT");
  sg::FaultInjector disk_full;
  disk_full.allow_write = [](const fs::path&) { return false; };
  Require(!sg::AtomicReplaceDirectory(live, actual, anterior, err, &disk_full), "4. disk full MUST fail");
  Require(!fs::exists(actual.parent_path() / "actual.tmp"), "4. staging tmp cleaned up");
  Require(ReadBytes(actual / "career.sav") == "PROFILE_V2_MONEY_85000_BLACKLIST_14", "4. actual intact");
  Require(ReadBytes(anterior / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "4. anterior intact");
  std::printf("  [PASS] 4. Simulated disk-full failure rolled back cleanly (%s)\n", err.c_str());

  // 5. Simulated crash/interruption right before commit (leaving orphaned .tmp from earlier run)
  WriteBytes(actual.parent_path() / "actual.tmp" / "career.sav", "PARTIAL_GARBAGE");
  sg::FaultInjector abort_commit;
  abort_commit.allow_commit = [](const fs::path&) { return false; };
  Require(!sg::AtomicReplaceDirectory(live, actual, anterior, err, &abort_commit), "5. aborted commit MUST fail");
  Require(!fs::exists(actual.parent_path() / "actual.tmp"), "5. orphan tmp removed");
  Require(ReadBytes(actual / "career.sav") == "PROFILE_V2_MONEY_85000_BLACKLIST_14", "5. actual intact after abort");
  std::printf("  [PASS] 5. Interrupted save & orphan .tmp cleaned with zero data loss\n");

  // 6. Bit-flip corruption detection inside `actual`, followed by atomic recovery from `anterior`
  WriteBytes(actual / "career.sav", "PROFILE_V2_CORRUPTED_BY_POWER_LOSS!");
  const auto bad_check = sg::ValidateSaveDirectory(actual);
  Require(!bad_check.ok, "6. bit-flip corruption MUST be detected by manifest");
  Require(sg::ValidateSaveDirectory(anterior).ok, "6. anterior still valid for recovery");
  Require(sg::AtomicReplaceDirectory(anterior, live, {}, err), "6. atomic recovery from anterior failed");
  Require(ReadBytes(live / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "6. recovered V1 payload");
  std::printf("  [PASS] 6. Bit-flip corruption detected (%s) and recovered atomically from anterior\n",
              bad_check.error.c_str());

  // 7. Failed import of tampered backup (manifest mismatch) rejected without overwriting live save
  const fs::path tampered_import = root / "bad_import";
  Require(sg::AtomicReplaceDirectory(live, tampered_import, {}, err), "7. prepare import fixture");
  WriteBytes(tampered_import / "career.sav", "TAMPERED_IMPORT_DATA_XX");
  Require(!sg::AtomicReplaceDirectory(tampered_import, live, anterior, err), "7. tampered import MUST fail");
  Require(ReadBytes(live / "career.sav") == "PROFILE_V1_MONEY_50000_BMW_M3", "7. live save intact after bad import");
  std::printf("  [PASS] 7. Failed/tampered import rejected; live save intact\n");

  fs::remove_all(root, ec);
  std::printf("ALL 7 DESTRUCTIVE SAVE-PROTECTION TESTS PASSED.\n");
  return 0;
}
