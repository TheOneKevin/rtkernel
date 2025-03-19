#pragma once

#include <memory>
#include <string>
#include <vector>

#include "tar/tar.h"

/**
 * @brief Virtual filesystem node
 */
class FsNode {
public:
   enum class Type { FILE, DIRECTORY };

   FsNode(std::string name, Type type, FsNode* parent = nullptr)
         : name_(std::move(name)), type_(type), parent_(parent) {}

   void addChild(std::unique_ptr<FsNode> child) {
      if (type_ == Type::DIRECTORY) {
         child->parent_ = this;
         children_.push_back(std::move(child));
      }
   }

   FsNode* findChild(const std::string& name) {
      for (const auto& child : children_) {
         if (child->name_ == name) {
            return child.get();
         }
      }
      return nullptr;
   }

   std::vector<FsNode*> getChildren() const {
      std::vector<FsNode*> result;
      for (const auto& child : children_) {
         result.push_back(child.get());
      }
      return result;
   }

   Type getType() const { return type_; }
   const std::string& getName() const { return name_; }
   FsNode* getParent() const { return parent_; }

private:
   std::string name_;
   Type type_;
   FsNode* parent_;
   std::vector<std::unique_ptr<FsNode>> children_;
};

/**
 * @brief File data storage
 */
struct FileData {
   const tar::PosixHeader* header;
   uint64_t size;
   void* file;
};

// ANSI escape codes
constexpr const char* CLEAR_LINE = "\033[2K\r";
constexpr const char* CURSOR_LEFT = "\033[D";
constexpr const char* COLOR_BLUE = "\033[1;34m";
constexpr const char* COLOR_GREEN = "\033[1;32m";
constexpr const char* COLOR_RESET = "\033[0m";

void buildFilesystem();
void populateExecutables();
std::string getFullPath(FsNode* node);
FsNode* resolvePath(const std::string& path);
FsNode* current_dir();
void chdir(FsNode*);
bool tryRunBuiltin(std::vector<std::string> const& parts);
bool hasFileData(std::string const&);
std::vector<std::string> const& getExecList();
