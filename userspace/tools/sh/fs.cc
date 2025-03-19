#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/constants.h"
#include "sh.h"
#include "tar/tar.h"     // For tar::Parser
#include "user/thread.h" // For user::thread functions

static std::unique_ptr<FsNode> g_root;
static FsNode* g_current_dir;
static std::unordered_map<std::string, FileData> g_file_data;
static std::vector<std::string> g_executables;

// Initialize the filesystem
void buildFilesystem() {
   // Create root directory
   g_root = std::make_unique<FsNode>("", FsNode::Type::DIRECTORY);
   g_current_dir = g_root.get();

   // Parse the tar file to build our virtual filesystem
   void* rd = reinterpret_cast<void*>(core::UserInitrdAddress);

   for (auto& file : tar::Parser{rd}) {
      std::string path(file.header->name);

      // Handle directory entries (usually end with /)
      bool is_dir = (path.back() == '/');
      if (is_dir) {
         path.pop_back(); // Remove trailing slash
      }

      // Use filesystem to split path components
      std::filesystem::path fs_path(path);
      std::vector<std::string> components;
      for (const auto& component : fs_path) {
         components.push_back(component.string());
      }

      // Add path to filesystem
      FsNode* current = g_root.get();

      for (size_t i = 0; i < components.size(); ++i) {
         const auto& component = components[i];
         bool is_last = (i == components.size() - 1);

         FsNode* child = current->findChild(component);
         if (!child) {
            FsNode::Type type = (is_last && !is_dir) ? FsNode::Type::FILE : FsNode::Type::DIRECTORY;
            auto new_node = std::make_unique<FsNode>(component, type);
            child = new_node.get();
            current->addChild(std::move(new_node));
         }

         current = child;
      }

      // Store file metadata for executable files
      if (!is_dir) {
         g_file_data[path] = {file.header, file.size, file.file};
      }
   }
}

// Get the full path to a node
std::string getFullPath(FsNode* node) {
   if (node == g_root.get()) {
      return "/";
   }

   std::filesystem::path path;
   FsNode* current = node;

   while (current != g_root.get()) {
      path = std::filesystem::path(current->getName()) / path;
      current = current->getParent();
   }

   // Convert to string with leading slash
   return "/" + path.string();
}

// Resolve a path to a filesystem node
FsNode* resolvePath(const std::string& path) {
   if (path.empty()) {
      return g_current_dir;
   }

   // Create a filesystem path and normalize it
   std::filesystem::path fs_path(path);

   // Handle absolute vs relative paths
   FsNode* current = fs_path.is_absolute() ? g_root.get() : g_current_dir;

   if (path == "/" || (fs_path.is_absolute() && fs_path.relative_path().empty())) {
      return g_root.get();
   }

   // If path is absolute, we need to skip the root
   std::filesystem::path rel_path = fs_path.is_absolute() ? fs_path.relative_path() : fs_path;

   // Navigate through each component of the path
   for (const auto& component : rel_path) {
      std::string comp_str = component.string();

      if (comp_str == ".") {
         continue;
      } else if (comp_str == "..") {
         if (current != g_root.get()) {
            current = current->getParent();
         }
      } else {
         FsNode* child = current->findChild(comp_str);
         if (!child) {
            return nullptr; // Path not found
         }
         current = child;
      }
   }

   return current;
}

// Find all executable files
void populateExecutables() {
   // Simplified approach - treat all files as potential executables
   for (const auto& [path, data] : g_file_data) {
      if (path.starts_with("bin/")) {
         g_executables.push_back(path);
      }
   }
}

// Get current directory
FsNode* current_dir() { return g_current_dir; }

// Change current directory (leave null for root)
void chdir(FsNode* node) {
   if (!node) {
      g_current_dir = g_root.get();
   } else {
      g_current_dir = node;
   }
}

// Check if g_file_data has the path
bool hasFileData(std::string const& path) { return g_file_data.find(path) != g_file_data.end(); }

// Return a view of the executables
std::vector<std::string> const& getExecList() { return g_executables; }
