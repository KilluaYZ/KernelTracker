#pragma once
#include <cstdint>
#include <fstream>
#include <iostream>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/DebugLoc.h>
#include <llvm/IR/InstVisitor.h>
#include <llvm/IR/PassManager.h>
#include <spdlog/spdlog.h>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace llvm;
using str_set_t = std::unordered_set<std::string>;
using str_vec_t = std::vector<std::string>;
namespace kerneltracker {

bool match_filename_lineno(const DebugLoc &Loc, std::string file_name,
                           int lineno) {
  if (Loc) {
    if (auto *Scope = dyn_cast_or_null<DIScope>(Loc.getScope())) {
      if (Scope->getFilename().contains(file_name) &&
          Loc.getLine() == static_cast<unsigned>(lineno)) {
        return true;
      }
    }
  }
  return false;
}

str_set_t readIgnoreLists(const str_vec_t &paths) {
  str_set_t result;
  for (auto &path : paths) {
    std::ifstream fs(path);
    if (!fs.is_open()) {
      spdlog::error("Could not read: {}", path);
      continue;
    }
    // read file line-by-line
    for (std::string line; std::getline(fs, line);) {
      llvm::StringRef ref(line);
      // ignoring comments and empty lines
      if (ref.starts_with("#") || ref == "\n") {
        continue;
      }
      // ignore `main`
      if (ref.contains("main")) {
        continue;
      }
      // process line with `discard` only
      if (!ref.contains("discard")) {
        continue;
      }
      // function name is between ':' and '='
      constexpr auto npos = llvm::StringRef::npos;
      auto s{ref.find(':')};
      auto e{ref.find('=')};
      if (s != npos && e != npos && s + 1 < e) {
        result.insert(ref.slice(s + 1, e).str());
      }
    }
  }
  return result;
}

}; // namespace kerneltracker