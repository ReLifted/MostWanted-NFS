#pragma once

#include <filesystem>
#include <string>

namespace nfsmw::sistema {

// Windows pickers return an empty path on cancellation.
std::filesystem::path ElegirIso(const std::filesystem::path& inicial);
std::filesystem::path ElegirCarpeta(const std::filesystem::path& inicial);
// Local paths only. URL schemes are blocked in the offline build.
void Abrir(const std::string& destino);
bool Relanzar(const std::string& argumentos);

}  // namespace nfsmw::sistema
