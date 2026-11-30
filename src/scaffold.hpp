// Starter-site scaffolding, shared by the CLI (`statigen init`) and the GUI.
#pragma once

#include <string>
#include <vector>

namespace sg {

// Writes a complete starter site into `targetDir`. Existing files are left
// untouched. Fails when the directory already contains files.
bool writeScaffold(const std::string& targetDir, std::string& error,
                   std::vector<std::string>* createdFiles = nullptr);

// Fills in the parts of a starter site that are not there yet, leaving any
// existing file alone. Used when a build finds no configuration.
bool writeMissingScaffold(const std::string& targetDir, std::string& error,
                          std::vector<std::string>* createdFiles = nullptr);

}  // namespace sg
