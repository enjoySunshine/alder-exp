#include "rapidjson/document.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/stream.h"
#include <cstdio>
#include <cstring>
#include <string>

// A stream that only ever holds `chunk` bytes: refill happens on Take when the
// current chunk is exhausted (same pattern as FileReadStream). Any parse code that
// relies on reading ahead would break when a cut falls inside the number.
struct ChunkedStream {
    typedef char Ch;
    ChunkedStream(const char* s, size_t n, size_t chunk)
        : src_(s), len_(n), pos_(0), chunk_(chunk), buffered_(chunk < n ? chunk : n), refills_(0) {}

    Ch Peek() const {
        // Only the already-loaded character may be peeked.
        return (pos_ < len_ && buffered_ > 0) ? src_[pos_] : '\0';
    }
    Ch Take() {
        if (pos_ >= len_) return '\0';
        Ch c = src_[pos_++];
        if (buffered_ > 0) --buffered_;
        if (buffered_ == 0 && pos_ < len_) {
            size_t rest = len_ - pos_;
            buffered_ = chunk_ < rest ? chunk_ : rest;
            ++refills_;
        }
        return c;
    }
    size_t Tell() const { return pos_; }
    void Put(Ch) {}
    void Flush() {}
    Ch* PutBegin() { return 0; }
    size_t PutEnd(Ch*) { return 0; }
    size_t Refills() const { return refills_; }

private:
    const char* src_;
    size_t len_;
    size_t pos_;
    size_t chunk_;
    size_t buffered_;
    size_t refills_;
};

static std::string dump(rapidjson::Document& d) {
    if (d.HasParseError()) return "ERR";
    rapidjson::StringBuffer buf;
    rapidjson::Writer<rapidjson::StringBuffer> w(buf);
    d.Accept(w);
    return buf.GetString();
}

static std::string whole(const char* in) {
    rapidjson::Document d;
    d.Parse(in);
    return dump(d);
}

static std::string strstream(const char* in) {
    rapidjson::StringStream ss(in);
    rapidjson::Document d;
    d.ParseStream(ss);
    return dump(d);
}

static std::string chunked(const char* in, size_t chunk) {
    ChunkedStream bs(in, std::strlen(in), chunk);
    rapidjson::Document d;
    d.ParseStream(bs);
    return dump(d);
}

static int failures = 0;

static void one(const char* name, const char* in, const char* expect) {
    std::string a = whole(in);
    std::string b = strstream(in);
    bool ok = (a == expect) && (b == expect);
    std::string detail;
    size_t len = std::strlen(in);
    for (size_t cut = 1; cut <= len; cut++) {
        std::string c = chunked(in, cut);
        if (c != expect) {
            ok = false;
            detail += " cut" + std::to_string(cut) + "=" + c;
        }
    }
    if (!ok) failures++;
    std::printf("%-8s in=%-7s whole=%-7s str=%-7s expect=%-7s %s%s\n",
                name, in, a.c_str(), b.c_str(), expect, ok ? "OK" : "FAIL", detail.c_str());
}

int main() {
    // Group 1
    one("exp", "1e+2", "100");
    one("EXP", "1E2", "100");
    one("trail", "1.", "1");
    one("ten", "10.", "10");
    one("dot", "1.0", "1.0");
    one("half", "1.5", "1.5");
    one("neg0", "-0.0", "-0.0");
    one("neg", "-1", "-1");

    // Group 2
    one("exp2", "2e+1", "20");
    one("trail2", "2.", "2");
    one("trail22", "22.", "22");
    one("dot2", "2.0", "2.0");
    one("half2", "2.5", "2.5");

    std::printf("failures=%d\n", failures);
    return failures != 0;
}
