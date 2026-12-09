#include "RequestRouter.h"

#include <vector>

#include "Utils.h"

// ------------------------------------------------------------------ Router
HttpResponse RequestRouter::dispatch(const HttpRequest& req) const {
    if (req.method == "POST") return handlePost(req);
    if (req.method == "PUT") return handlePut(req);
    return rejectUnsupported(req);
}

HttpResponse RequestRouter::rejectUnsupported(const HttpRequest& req) const {
    HttpResponse r = HttpResponse::text(
        405, "405 Method Not Allowed: method " + req.method + " không được hỗ trợ. Allowed: POST, PUT");
    r.headers["Allow"] = "POST, PUT";
    return r;
}

// ------------------------------------------------------------- PostHandler
namespace {
bool validEmail(const std::string& e) {
    if (e.empty() || e.size() > 254) return false;
    size_t at = e.find('@');
    if (at == std::string::npos || at == 0 || e.find('@', at + 1) != std::string::npos) return false;
    std::string domain = e.substr(at + 1);
    size_t dot = domain.find('.');
    if (dot == std::string::npos || dot == 0 || domain.back() == '.') return false;
    for (unsigned char c : e)
        if (c <= 0x20 || c == 0x7f) return false;
    return true;
}
}  // namespace

HttpResponse PostHandler::handle(const HttpRequest& req) const {
    if (req.path() != "/api/submit")
        return HttpResponse::json(404, R"({"status":"error","message":"Tuyến không tồn tại"})");

    const std::string* ct = req.header("content-type");
    std::string type = ct ? util::toLower(util::trim(ct->substr(0, ct->find(';')))) : "";
    if (type != "application/x-www-form-urlencoded")
        return HttpResponse::json(
            415, R"({"status":"error","message":"Chỉ hỗ trợ application/x-www-form-urlencoded"})");

    bool ok = true;
    auto form = util::parseForm(req.body, ok);
    if (!ok)
        return HttpResponse::json(400, R"({"status":"error","message":"Body form-urlencoded sai định dạng"})");

    std::vector<std::string> errors;
    auto get = [&](const char* k) -> std::string {
        auto it = form.find(k);
        return it == form.end() ? "" : util::trim(it->second);
    };
    std::string name = get("name"), email = get("email"), age = get("age");

    if (name.empty()) errors.push_back("name: bắt buộc");
    else if (name.size() > 64) errors.push_back("name: tối đa 64 ký tự");
    if (email.empty()) errors.push_back("email: bắt buộc");
    else if (!validEmail(email)) errors.push_back("email: sai định dạng");
    long long ageVal = 0;
    if (age.empty()) errors.push_back("age: bắt buộc");
    else if (!util::parseNonNegInt(age, ageVal) || ageVal < 1 || ageVal > 120)
        errors.push_back("age: phải là số nguyên từ 1 đến 120");

    if (!errors.empty()) {
        std::string arr;
        for (size_t i = 0; i < errors.size(); ++i) {
            if (i) arr += ",";
            arr += "\"" + util::jsonEscape(errors[i]) + "\"";
        }
        return HttpResponse::json(400, "{\"status\":\"error\",\"errors\":[" + arr + "]}");
    }
    return HttpResponse::json(200, "{\"status\":\"ok\",\"message\":\"Du lieu hop le\",\"name\":\"" +
                                       util::jsonEscape(name) + "\",\"email\":\"" +
                                       util::jsonEscape(email) + "\",\"age\":" + std::to_string(ageVal) + "}");
}

// -------------------------------------------------------------- PutHandler
HttpResponse PutHandler::handle(const HttpRequest& req) const {
    // 3. Tách và giải mã từng path segment.
    std::string path = req.path();
    std::vector<std::string> segments;
    size_t pos = 1;  // bỏ '/' đầu
    while (pos <= path.size()) {
        size_t slash = path.find('/', pos);
        std::string raw = path.substr(pos, slash == std::string::npos ? std::string::npos : slash - pos);
        std::string dec;
        if (!util::urlDecode(raw, dec, false))
            return HttpResponse::json(400, R"({"status":"error","message":"Percent-encoding sai"})");
        segments.push_back(dec);
        if (slash == std::string::npos) break;
        pos = slash + 1;
    }

    // 4-5. FileStore xác thực và ghi tệp.
    StoreResult r = store_.saveAtomic(segments, req.body);
    using Code = StoreResult::Code;
    switch (r.code) {
        case Code::Created:
        case Code::Replaced: {
            HttpResponse resp = HttpResponse::json(
                r.code == Code::Created ? 201 : 200,
                "{\"status\":\"saved\",\"path\":\"/" + util::jsonEscape(r.relPath) +
                    "\",\"bytes\":" + std::to_string(r.bytes) + "}");
            if (r.code == Code::Created) resp.headers["Location"] = "/" + r.relPath;
            return resp;
        }
        case Code::BadPath:
            return HttpResponse::json(400, "{\"status\":\"error\",\"message\":\"" + util::jsonEscape(r.message) + "\"}");
        case Code::Conflict:
            return HttpResponse::json(409, "{\"status\":\"error\",\"message\":\"" + util::jsonEscape(r.message) + "\"}");
        default:
            util::log("PUT lỗi I/O: " + r.message);
            return HttpResponse::json(500, R"({"status":"error","message":"Lỗi lưu tệp"})");
    }
}
