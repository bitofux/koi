/*
 * PROJECT : KOI
 * FILE    : test_frame.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-22
 * BRIEF   : 帧编解码测试
 */

#include <koi/common/frame.hpp>

#include <string>

#include "support/check.hpp"

using namespace koi::common;

namespace {

// 编码后的字节布局是否符合协议约定（大端）
void test_encode_layout() {
    Frame f;
    f.cmd = kCmdPing;
    f.status = 0x0102;
    f.seq = 0x03040506;
    f.payload = "hi";

    const std::string bytes = encode(f);
    CHECK(bytes.size() == kHeaderSize + 2);

    // magic "KOI\0"
    CHECK(bytes[0] == 'K');
    CHECK(bytes[1] == 'O');
    CHECK(bytes[2] == 'I');
    CHECK(bytes[3] == '\0');
    // cmd = 0x0001
    CHECK(bytes[4] == '\0');
    CHECK(bytes[5] == '\x01');
    // status = 0x0102
    CHECK(bytes[6] == '\x01');
    CHECK(bytes[7] == '\x02');
    // seq = 0x03040506
    CHECK(bytes[8] == '\x03');
    CHECK(bytes[9] == '\x04');
    CHECK(bytes[10] == '\x05');
    CHECK(bytes[11] == '\x06');
    // len = 2
    CHECK(bytes[12] == '\0');
    CHECK(bytes[13] == '\0');
    CHECK(bytes[14] == '\0');
    CHECK(bytes[15] == '\x02');
    // payload
    CHECK(bytes.substr(kHeaderSize) == "hi");
}

// 编码再解码应还原出同一条消息
void test_roundtrip() {
    Frame in;
    in.cmd = 42;
    in.status = 7;
    in.seq = 123456;
    in.payload = std::string("\0K\0I", 4); // 含 '\0' 的二进制负载

    std::string buf = encode(in);
    Frame out;
    CHECK(decode_one(buf, out) == DecodeStatus::kOk);
    CHECK(buf.empty());
    CHECK(out.cmd == in.cmd);
    CHECK(out.status == in.status);
    CHECK(out.seq == in.seq);
    CHECK(out.payload == in.payload);
}

// 空 payload 也能编解码
void test_empty_payload() {
    Frame in;
    in.cmd = kCmdPing;
    in.seq = 1;

    std::string buf = encode(in);
    CHECK(buf.size() == kHeaderSize);

    Frame out;
    CHECK(decode_one(buf, out) == DecodeStatus::kOk);
    CHECK(out.cmd == kCmdPing);
    CHECK(out.seq == 1);
    CHECK(out.payload.empty());
}

// 半包：逐字节喂入，只有最后一字节到齐才解出
void test_partial() {
    Frame in;
    in.cmd = kCmdPing;
    in.seq = 9;
    in.payload = "hello";
    const std::string full = encode(in);

    std::string buf;
    Frame out;
    for (std::size_t i = 0; i + 1 < full.size(); ++i) {
        buf.push_back(full[i]);
        CHECK(decode_one(buf, out) == DecodeStatus::kNeedMore);
        CHECK(buf.size() == i + 1); // 不够时不消费
    }
    buf.push_back(full.back());
    CHECK(decode_one(buf, out) == DecodeStatus::kOk);
    CHECK(buf.empty());
    CHECK(out.payload == "hello");
}

// 粘包：一个缓冲里两帧，连续两次取出
void test_two_frames() {
    Frame a;
    a.cmd = kCmdPing;
    a.seq = 1;
    a.payload = "first";

    Frame b;
    b.cmd = 2;
    b.seq = 2;
    b.payload = "second";

    std::string buf = encode(a) + encode(b);
    Frame out;
    CHECK(decode_one(buf, out) == DecodeStatus::kOk);
    CHECK(out.seq == 1);
    CHECK(out.payload == "first");
    CHECK(decode_one(buf, out) == DecodeStatus::kOk);
    CHECK(out.seq == 2);
    CHECK(out.payload == "second");
    CHECK(buf.empty());
    CHECK(decode_one(buf, out) == DecodeStatus::kNeedMore);
}

// magic 不对 -> kBadMagic
void test_bad_magic() {
    Frame in;
    in.cmd = kCmdPing;
    in.payload = "abc";
    std::string buf = encode(in);
    buf[0] = 'X';

    Frame out;
    CHECK(decode_one(buf, out) == DecodeStatus::kBadMagic);
    CHECK(buf.size() == kHeaderSize + 3); // 出错不消费
}

// len 超过上限 -> kTooLarge
void test_too_large() {
    Frame in;
    in.cmd = kCmdPing;
    std::string buf = encode(in);
    // 把 len 字段改成 kPayloadMax + 1（大端 0x01000001）
    buf[12] = '\x01';
    buf[13] = '\x00';
    buf[14] = '\x00';
    buf[15] = '\x01';

    Frame out;
    CHECK(decode_one(buf, out) == DecodeStatus::kTooLarge);
    CHECK(buf.size() == kHeaderSize);
}

} // namespace

int main() {
    test_encode_layout();
    test_roundtrip();
    test_empty_payload();
    test_partial();
    test_two_frames();
    test_bad_magic();
    test_too_large();
    return 0;
}
