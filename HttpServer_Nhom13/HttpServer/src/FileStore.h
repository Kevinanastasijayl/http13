#pragma once
// Tầng Ứng dụng & lưu trữ: FileStore chỉ chịu trách nhiệm đường dẫn và byte tệp.
#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

struct StoreResult {
    enum class Code { Created, Replaced, BadPath, Conflict, IoError };
    Code code = Code::IoError;
    std::string message;
    std::string relPath;  // đường dẫn tương đối trong root, dạng a/b/c.txt
    size_t bytes = 0;
};

class FileStore {
public:
    explicit FileStore(std::filesystem::path root) : root_(std::move(root)) {}

    bool init(std::string& err);  // tạo root nếu chưa có và chuẩn hóa đường dẫn

    // Xác thực các segment đã giải mã và bảo đảm đích nằm trong root.
    bool resolveSafePath(const std::vector<std::string>& segments, std::filesystem::path& out,
                         std::string& err) const;

    // Ghi tệp tạm cùng thư mục; chỉ khi đủ byte mới thay thế đích.
    StoreResult saveAtomic(const std::vector<std::string>& segments, const std::string& data);

    const std::filesystem::path& root() const { return root_; }

private:
    std::filesystem::path root_;
    std::atomic<unsigned long long> tmpCounter_{0};
};
