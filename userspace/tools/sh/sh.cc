#include "sh.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "user/thread.h"

// Global variables
static std::string g_input_line;
static std::vector<std::string> g_input_history;
static size_t g_history_index = 0;

// Display the shell prompt with current directory
static void showPrompt() {
   std::string path = getFullPath(current_dir());
   printf("\r%s>\e[K ", path.c_str());
   fflush(stdout);
}

// Try to find and run the executable
static void tryRunExec(std::vector<std::string> const& parts) {
   // Check if it's an executable
   bool found = false;
   std::string exec_path;
   auto& command = parts[0];
   // Check if command is a full path or just a name
   if (command.find('/') != std::string::npos) {
      // Full path specified
      if (hasFileData(command)) {
         exec_path = command;
         found = true;
      }
   } else {
      // Check in the current directory first
      std::string current_path = getFullPath(current_dir());
      if (current_path == "/") {
         current_path = "";
      }
      std::string local_path = current_path + "/" + command;
      // Remove leading slash for comparison with executables
      if (!local_path.empty() && local_path[0] == '/') {
         local_path = local_path.substr(1);
      }
      // Try to find in executables
      for (const auto& exec : getExecList()) {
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
   if (!found) {
      printf("%s: command not found\r\n", command.c_str());
      return;
   }
   printf("Executing: %s\r\n", exec_path.c_str());
   // Find the executable in our file data
   if (hasFileData(exec_path)) {
      // Launch the program by name
      int priority = 10; // Default priority
      auto id = user::thread::create(priority, exec_path.c_str());
      user::thread::wait_for(id);
      printf("\e[?25h");
      fflush(stdout);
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
      if (!part.empty()) parts.push_back(part);
      start = end + 1;
      end = cmd_line.find(' ', start);
   }
   if (start < cmd_line.size()) {
      parts.push_back(cmd_line.substr(start));
   }
   if (parts.empty()) {
      return;
   }
   // Try to run a builtin command, if it fails, then run an executable
   if (!tryRunBuiltin(parts)) {
      tryRunExec(parts);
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
               completion = prefix.substr(0, last_slash + 1) + child->getName();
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
      for (const auto& exec : getExecList()) {
         size_t pos = exec.find_last_of('/');
         std::string exec_name = (pos != std::string::npos) ? exec.substr(pos + 1) : exec;
         if (exec_name.find(prefix) == 0) {
            completions.push_back(exec_name);
         }
      }
   }

   if (completions.empty()) {
      return;
   } else if (completions.size() == 1) {
      g_input_line = base_command + completions[0];
      printf("%s", CLEAR_LINE);
      showPrompt();
      printf("%s", g_input_line.c_str());
   } else {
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