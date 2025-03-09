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
#include "tar/tar.h"     // For tar::Parser
#include "user/thread.h" // For user::thread functions

#include "sh.h"

// ANSI escape codes
constexpr const char* CLEAR_LINE = "\033[2K\r";
constexpr const char* CURSOR_LEFT = "\033[D";
constexpr const char* COLOR_BLUE = "\033[1;34m";
constexpr const char* COLOR_GREEN = "\033[1;32m";
constexpr const char* COLOR_RESET = "\033[0m";

// Global variables
static std::unique_ptr<FsNode> g_root;
static FsNode* g_current_dir;
static std::unordered_map<std::string, FileData> g_file_data;
static std::vector<std::string> g_executables;
static std::string g_input_line;
static std::vector<std::string> g_input_history;
static size_t g_history_index = 0;

// Function prototypes
static void buildFilesystem();
static void populateExecutables();
static void showPrompt();
static void executeCommand(const std::string& cmd_line);
static void handleTabCompletion();
static void handleHistoryNavigation(int direction);
static std::string getFullPath(FsNode* node);
static FsNode* resolvePath(const std::string& path);
static void executeProcess(const std::string& path);
static void listDirectory(const std::string& path);

// Initialize the filesystem
static void buildFilesystem() {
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

// Find all executable files
static void populateExecutables() {
   // Simplified approach - treat all files as potential executables
   for (const auto& [path, data] : g_file_data) {
      g_executables.push_back(path);
   }
}

// Display the shell prompt with current directory
static void showPrompt() {
   std::string path = getFullPath(g_current_dir);
   printf("%s> ", path.c_str());
   fflush(stdout);
}

// Get the full path to a node
static std::string getFullPath(FsNode* node) {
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
static FsNode* resolvePath(const std::string& path) {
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

// List the contents of a directory with colors and sorting
static void listDirectory(const std::string& path) {
   FsNode* dir = resolvePath(path);

   if (!dir) {
      printf("ls: cannot access '%s': No such file or directory\r\n", path.c_str());
      return;
   }

   if (dir->getType() != FsNode::Type::DIRECTORY) {
      // If it's a file, just print its name
      printf("%s\r\n", dir->getName().c_str());
      return;
   }

   // Get all children and sort them (directories first, then alphabetically)
   auto children = dir->getChildren();
   std::sort(children.begin(), children.end(), [](const FsNode* a, const FsNode* b) {
      // First sort by type (directories first)
      if (a->getType() != b->getType()) {
         return a->getType() == FsNode::Type::DIRECTORY;
      }
      // Then sort alphabetically
      return a->getName() < b->getName();
   });

   // Print directory path
   std::string dirPath = getFullPath(dir);
   if (dirPath != getFullPath(g_current_dir)) {
      printf("Contents of %s:\r\n", dirPath.c_str());
   }

   // Print the sorted, colored directory listing
   for (const auto* child : children) {
      if (child->getType() == FsNode::Type::DIRECTORY) {
         printf("%s%s/%s\r\n", COLOR_BLUE, child->getName().c_str(), COLOR_RESET);
      } else {
         if (std::find(g_executables.begin(), g_executables.end(),
                       getFullPath(const_cast<FsNode*>(child)).substr(1)) != g_executables.end()) {
            // Executable files in green
            printf("%s%s%s\r\n", COLOR_GREEN, child->getName().c_str(), COLOR_RESET);
         } else {
            // Regular files
            printf("%s\r\n", child->getName().c_str());
         }
      }
   }
}

// Execute an external process
static void executeProcess(const std::string& path) {
   // Find the executable in our file data
   if (g_file_data.find(path) != g_file_data.end()) {
      // Launch the program by name
      int priority = 10; // Default priority
      auto id = user::thread::create(priority, path.c_str());
      user::thread::wait_for(id);

      // In a real implementation, we might want to wait for the process
      // to complete before returning to the shell prompt
   }
}

// Parse and execute a shell command
static void executeCommand(const std::string& cmd_line) {
   // Parse command and arguments
   std::vector<std::string> parts;
   size_t start = 0;
   size_t end = cmd_line.find(' ');

   while (end != std::string::npos) {
      std::string part = cmd_line.substr(start, end - start);
      if (!part.empty()) {
         parts.push_back(part);
      }
      start = end + 1;
      end = cmd_line.find(' ', start);
   }

   if (start < cmd_line.size()) {
      parts.push_back(cmd_line.substr(start));
   }

   if (parts.empty()) {
      return;
   }

   const std::string& command = parts[0];

   if (command == "exit") {
      // Exit the shell
      printf("Exiting shell...\r\n");
      user::thread::exit();
   } else if (command == "ls") {
      // List contents of specified directory or current directory
      if (parts.size() < 2) {
         listDirectory("");
      } else {
         listDirectory(parts[1]);
      }
   } else if (command == "cd") {
      // Change directory
      if (parts.size() < 2) {
         // Go to root
         g_current_dir = g_root.get();
         return;
      }

      const std::string& target = parts[1];
      FsNode* new_dir = resolvePath(target);

      if (!new_dir) {
         printf("cd: %s: No such directory\r\n", target.c_str());
      } else if (new_dir->getType() != FsNode::Type::DIRECTORY) {
         printf("cd: %s: Not a directory\r\n", target.c_str());
      } else {
         g_current_dir = new_dir;
      }
   } else if (command == "pwd") {
      // Print working directory
      printf("%s\r\n", getFullPath(g_current_dir).c_str());
   } else {
      // Check if it's an executable
      bool found = false;
      std::string exec_path;

      // Check if command is a full path or just a name
      if (command.find('/') != std::string::npos) {
         // Full path specified
         if (g_file_data.find(command) != g_file_data.end()) {
            exec_path = command;
            found = true;
         }
      } else {
         // Check in the current directory first
         std::string current_path = getFullPath(g_current_dir);
         if (current_path == "/") {
            current_path = "";
         }
         std::string local_path = current_path + "/" + command;

         // Remove leading slash for comparison with executables
         if (!local_path.empty() && local_path[0] == '/') {
            local_path = local_path.substr(1);
         }

         // Try to find in executables
         for (const auto& exec : g_executables) {
            // Check if it matches the full path or just the filename
            size_t pos = exec.find_last_of('/');
            std::string exec_name = (pos != std::string::npos) ? exec.substr(pos + 1) : exec;

            if (exec == local_path || exec_name == command) {
               exec_path = exec;
               found = true;
               break;
            }
         }
      }

      if (found) {
         printf("Executing: %s\r\n", exec_path.c_str());
         executeProcess(exec_path);
      } else {
         printf("%s: command not found\r\n", command.c_str());
      }
   }
}

// Handle tab completion
static void handleTabCompletion() {
   // Find the last word of the current input line
   size_t last_space = g_input_line.find_last_of(' ');
   std::string prefix;
   std::string base_command;

   if (last_space == std::string::npos) {
      // No space in input - attempting to complete a command
      prefix = g_input_line;
      base_command = "";
   } else {
      // Complete an argument (like a path)
      prefix = g_input_line.substr(last_space + 1);
      base_command = g_input_line.substr(0, last_space + 1);
   }
   size_t last_slash = prefix.find_last_of('/');

   // Determine the type of completion based on the command
   bool is_cd = (base_command.find("cd ") == 0);
   bool is_ls = (base_command.find("ls ") == 0);

   std::vector<std::string> completions;

   if (is_cd || is_ls) {
      // Complete paths using filesystem
      std::filesystem::path fs_path(prefix);
      std::string dir_path = fs_path.parent_path().string();
      std::string name_prefix = fs_path.filename().string();

      // Resolve the directory part
      FsNode* dir = resolvePath(dir_path);
      if (!dir || dir->getType() != FsNode::Type::DIRECTORY) {
         return;
      }
      // Get the children that match the name prefix
      for (auto* child : dir->getChildren()) {
         if (child->getName().find(name_prefix) == 0) {
            std::string completion;

            if (last_slash != std::string::npos) {
               completion = prefix.substr(0, last_slash+1) + child->getName();
            } else {
               completion = child->getName();
            }

            if (child->getType() == FsNode::Type::DIRECTORY) {
               completion += "/";
            }

            if (is_cd && child->getType() != FsNode::Type::DIRECTORY) {
               continue; // Only show directories for cd command
            }

            completions.push_back(completion);
         }
      }
   } else if (base_command.empty()) {
      // Complete commands
      static const std::vector<std::string> builtin_commands = {"cd", "ls", "pwd", "exit"};

      for (const auto& cmd : builtin_commands) {
         if (cmd.find(prefix) == 0) {
            completions.push_back(cmd);
         }
      }

      // Also complete executable names
      for (const auto& exec : g_executables) {
         size_t pos = exec.find_last_of('/');
         std::string exec_name = (pos != std::string::npos) ? exec.substr(pos + 1) : exec;

         if (exec_name.find(prefix) == 0) {
            completions.push_back(exec_name);
         }
      }
   }

   if (completions.empty()) {
      // No completions found
      return;
   }

   if (completions.size() == 1) {
      // Single completion - apply it
      g_input_line = base_command + completions[0];
      printf("%s", CLEAR_LINE);
      showPrompt();
      printf("%s", g_input_line.c_str());
   } else {
      // Multiple completions - show them all
      printf("\r\n");
      for (const auto& comp : completions) {
         if (comp.back() == '/') {
            printf("%s%s%s  ", COLOR_BLUE, comp.c_str(), COLOR_RESET);
         } else {
            printf("%s  ", comp.c_str());
         }
      }
      printf("\r\n");

      // Find common prefix
      std::string common = completions[0];
      for (size_t i = 1; i < completions.size(); ++i) {
         size_t j = 0;
         while (j < common.size() && j < completions[i].size() && common[j] == completions[i][j]) {
            j++;
         }
         common = common.substr(0, j);
      }

      if (common.size() > prefix.size()) {
         g_input_line = base_command + common;
      }

      // Redisplay prompt and input
      showPrompt();
      printf("%s", g_input_line.c_str());
   }
}

// Navigate through command history
static void handleHistoryNavigation(int direction) {
   if (g_input_history.empty()) {
      return;
   }

   if (direction < 0 && g_history_index > 0) {
      // Up - older commands
      g_history_index--;
   } else if (direction > 0 && g_history_index < g_input_history.size()) {
      // Down - newer commands
      g_history_index++;
   } else {
      return;
   }

   // Clear current line
   printf("%s", CLEAR_LINE);
   showPrompt();

   if (g_history_index < g_input_history.size()) {
      g_input_line = g_input_history[g_history_index];
      printf("%s", g_input_line.c_str());
   } else {
      // Past the end of history - show an empty line
      g_input_line.clear();
   }
}

// Main function to run the shell
int main() {
   printf("Simple Shell for Custom Kernel\r\n");
   printf("Type 'exit' to quit\r\n\r\n");

   // Initialize filesystem and executables
   buildFilesystem();
   populateExecutables();

   g_input_line.reserve(256);

   // Main shell loop
   while (true) {
      showPrompt();
      while (true) {
         char c = getc(stdin);
         if (c == '\r' || c == '\n') {
            printf("\r\n");
            if (!g_input_line.empty()) {
               executeCommand(g_input_line);
               g_input_history.push_back(g_input_line);
               g_history_index = g_input_history.size();
               g_input_line.clear();
            }
            break;
         } else if (c == '\t') {
            handleTabCompletion();
         } else if (c == 127 || c == 8) { // Backspace
            if (!g_input_line.empty()) {
               g_input_line.pop_back();
               printf("%s%s", CURSOR_LEFT, CLEAR_LINE);
               showPrompt();
               printf("%s", g_input_line.c_str());
            }
         } else if (c == 27) { // Escape sequence
            char seq[2];
            if (fread(seq, 1, 2, stdin) == 2) {
               // Arrow keys: seq[0] is '[', seq[1] is 'A'/'B'/'C'/'D'
               if (seq[0] == '[') {
                  if (seq[1] == 'A') { // Up arrow
                     handleHistoryNavigation(-1);
                  } else if (seq[1] == 'B') { // Down arrow
                     handleHistoryNavigation(1);
                  }
               }
            }
         } else if (std::isprint(c)) {
            g_input_line += c;
            printf("%c", c);
         } else {
            printf("%02x", (int)c);
         }
         fflush(stdout);
      }
   }

   return 0;
}