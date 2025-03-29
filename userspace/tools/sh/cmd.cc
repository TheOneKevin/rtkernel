#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "sh.h"
#include "user/thread.h"

// List the contents of a directory with colors and sorting
static void listDirectory(const std::string& path) {
   FsNode* dir = resolvePath(path);
   if (!dir) {
      printf("ls: cannot access '%s': No such file or directory\r\n", path.c_str());
      return;
   }
   // If it's a file, just print its name
   if (dir->getType() != FsNode::Type::DIRECTORY) {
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
   if (dirPath != getFullPath(current_dir())) {
      printf("Contents of %s:\r\n", dirPath.c_str());
   }

   // Print the sorted, colored directory listing
   for (const auto* child : children) {
      if (child->getType() == FsNode::Type::DIRECTORY) {
         printf("%s%s/%s\r\n", COLOR_BLUE, child->getName().c_str(), COLOR_RESET);
      } else {
         auto xcs = getExecList();
         auto path = getFullPath(const_cast<FsNode*>(child)).substr(1);
         if (std::find(xcs.begin(), xcs.end(), path) != xcs.end()) {
            // Executable files in green
            printf("%s%s%s\r\n", COLOR_GREEN, child->getName().c_str(), COLOR_RESET);
         } else {
            // Regular files
            printf("%s\r\n", child->getName().c_str());
         }
      }
   }
}

bool tryRunBuiltin(std::vector<std::string> const& parts) {
   const std::string& command = parts[0];
   if(command == "clear") {
      printf("\e[1;1H\e[2J\e[?25h");
      fflush(stdout);
   } else if (command == "exit") {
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
         chdir(nullptr);
         return true;
      }
      const std::string& target = parts[1];
      FsNode* new_dir = resolvePath(target);
      if (!new_dir) {
         printf("cd: %s: No such directory\r\n", target.c_str());
      } else if (new_dir->getType() != FsNode::Type::DIRECTORY) {
         printf("cd: %s: Not a directory\r\n", target.c_str());
      } else {
         chdir(new_dir);
      }
   } else if (command == "pwd") {
      // Print working directory
      printf("%s\r\n", getFullPath(current_dir()).c_str());
   } else {
      return false;
   }
   return true;
}