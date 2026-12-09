#include "FileStore.h"

#include <fstream>
#include <functional>
#include <thread>

namespace fs = std::filesystem;

namespace {
bool isInside(const fs::path& base, const fs::path& p) {
    auto b = base.begin(), be = base.end();
    auto q = p.begin(), qe = p.end();
    for (; b != be; ++b, ++q) {
        if (q == qe || *b != *q) return false;
    }
    return true;
}

bool validSegment(const std::string& s, std::string& err) {
    if (s.empty()) { err = "Path có segment rỗng"; return false; }
    if (s == "." || s == "..") { err = "Path chứa '.' hoặc '..'"; return false; }
    if (s.size() > 255) { err = "Segment quá dài"; return false; }
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            err = "Segment chứa ký tự không an toàn";
            return false;
        }
    }
    if (s.back() == '.' || s.back() == ' ') { err = "Segment kết thúc bằng '.' hoặc khoảng trắng"; return false; }
    if (s.rfind(".upload_", 0) == 0) { err = "Tên segment dành riêng"; return false; }
    return true;
}
}  // namespace

bool FileStore::init(std::string& err) {
    std::error_code ec;
    fs::create_directories(root_, ec);
    if (ec) {
        err = "Không tạo được thư mục root '" + root_.string() + "': " + ec.message();
        return false;
    }
    root_ = fs::canonical(root_, ec);
    if (ec) {
        err = "Không chuẩn hóa được root: " + ec.message();
        return false;
    }
    return true;
}

bool FileStore::resolveSafePath(const std::vector<std::string>& segments, fs::path& out,
                                std::string& err) const {
    if (segments.empty()) { err = "Path rỗng"; return false; }
    fs::path p = root_;
    for (const std::string& s : segments) {
        if (!validSegment(s, err)) return false;
        p /= fs::u8path(s);
    }
    p = p.lexically_normal();
    if (!isInside(root_, p)) { err = "Đích nằm ngoài root"; return false; }

    // Chặn symlink thoát khỏi root.
    std::error_code ec;
    fs::path real = fs::weakly_canonical(p, ec);
    if (ec || !isInside(root_, real)) { err = "Đích nằm ngoài root"; return false; }
    out = p;
    return true;
}

StoreResult FileStore::saveAtomic(const std::vector<std::string>& segments, const std::string& data) {
    StoreResult res;
    fs::path dest;
    std::string err;
    if (!resolveSafePath(segments, dest, err)) {
        res.code = StoreResult::Code::BadPath;
        res.message = err;
        return res;
    }
    std::error_code ec;
    if (fs::is_directory(dest, ec)) {
        res.code = StoreResult::Code::Conflict;
        res.message = "Đích là một thư mục";
        return res;
    }
    bool existed = fs::exists(dest, ec);

    fs::create_directories(dest.parent_path(), ec);
    if (ec) {
        res.code = StoreResult::Code::Conflict;
        res.message = "Không tạo được thư mục cha: " + ec.message();
        return res;
    }

    fs::path tmp = dest.parent_path() /
                   (".upload_" + std::to_string(tmpCounter_++) + "_" +
                    std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()) % 100000) + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) {
            res.code = StoreResult::Code::IoError;
            res.message = "Không mở được tệp tạm";
            return res;
        }
        f.write(data.data(), static_cast<std::streamsize>(data.size()));
        f.flush();
        if (!f) {
            f.close();
            fs::remove(tmp, ec);
            res.code = StoreResult::Code::IoError;
            res.message = "Ghi tệp tạm thất bại";
            return res;
        }
    }
    fs::rename(tmp, dest, ec);  // thay thế đích; giữ bản cũ nếu thất bại
    if (ec) {
        std::error_code ec2;
        fs::remove(tmp, ec2);
        res.code = StoreResult::Code::IoError;
        res.message = "Không thay thế được tệp đích: " + ec.message();
        return res;
    }

    res.code = existed ? StoreResult::Code::Replaced : StoreResult::Code::Created;
    res.bytes = data.size();
    res.relPath = fs::relative(dest, root_).generic_string();
    res.message = "OK";
    return res;
}
