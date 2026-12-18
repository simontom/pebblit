// Feature 5b: the portal's request-head parser (everything before authentication).
#include <unity.h>

#include <cstring>
#include <string>

#include "core_suites.h"
#include "http_head.h"

namespace {

pet::HeadParse parse(const std::string& s, pet::HttpHead& h) { return pet::parseHttpHead(s.data(), s.size(), h); }

void test_head_post_fields() {
  pet::HttpHead h;
  std::string req =
      "POST /x HTTP/1.1\r\nHost: 192.168.1.59\r\nOrigin:  http://192.168.1.59 \r\n"
      "content-type: Application/Octet-Stream; charset=x\r\nCONTENT-LENGTH: 161\r\nX-Other: 1\r\n\r\nBODY";
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse(req, h)));
  TEST_ASSERT_EQUAL(int(pet::HttpMethod::Post), int(h.method));
  TEST_ASSERT_EQUAL_STRING("/x", h.path);
  TEST_ASSERT_EQUAL_STRING("192.168.1.59", h.host);
  TEST_ASSERT_EQUAL_STRING("http://192.168.1.59", h.origin);
  TEST_ASSERT_EQUAL_STRING("application/octet-stream", h.contentType);
  TEST_ASSERT_EQUAL(161, h.contentLength);
  TEST_ASSERT_EQUAL(req.size() - 4, h.headLen);  // the body starts right after
}

void test_head_get_query_and_defaults() {
  pet::HttpHead h;
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse("GET /?a=1 HTTP/1.0\r\n\r\n", h)));
  TEST_ASSERT_EQUAL(int(pet::HttpMethod::Get), int(h.method));
  TEST_ASSERT_EQUAL_STRING("/", h.path);
  TEST_ASSERT_EQUAL(-1, h.contentLength);
  TEST_ASSERT_EQUAL_STRING("", h.host);
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse("PUT /x HTTP/1.1\r\n\r\n", h)));
  TEST_ASSERT_EQUAL(int(pet::HttpMethod::Other), int(h.method));
  std::string longPath = "GET /" + std::string(100, 'a') + " HTTP/1.1\r\n\r\n";
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse(longPath, h)));
  TEST_ASSERT_EQUAL_STRING("", h.path);  // too long: matches no route
  std::string longHost = "GET / HTTP/1.1\r\nHost: " + std::string(100, 'h') + "\r\n\r\n";
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse(longHost, h)));
  TEST_ASSERT_EQUAL_STRING("", h.host);  // fails the allowlist later
}

void test_head_need_more_and_too_big() {
  pet::HttpHead h;
  TEST_ASSERT_EQUAL(int(pet::HeadParse::NeedMore), int(parse("", h)));
  TEST_ASSERT_EQUAL(int(pet::HeadParse::NeedMore), int(parse("GET / HTTP/1.1\r\nHost: a\r\n", h)));
  std::string big = "GET / HTTP/1.1\r\nX: " + std::string(pet::kHttpMaxHead, 'x');
  TEST_ASSERT_EQUAL(int(pet::HeadParse::TooBig), int(parse(big, h)));
  std::string late = "GET / HTTP/1.1\r\nX: " + std::string(pet::kHttpMaxHead - 22, 'x') + "\r\n\r\n";
  TEST_ASSERT_TRUE(late.size() > pet::kHttpMaxHead);
  TEST_ASSERT_EQUAL(int(pet::HeadParse::TooBig), int(parse(late, h)));  // blank line beyond the cap
}

void test_head_rejects_bad_input() {
  pet::HttpHead h;
  const char* bad[] = {
      "GET\r\n\r\n",
      "GET / FTP/1.0\r\n\r\n",
      "GET x HTTP/1.1\r\n\r\n",
      "GET  HTTP/1.1\r\n\r\n",
      "POST /x HTTP/1.1\r\nContent-Length: 5\r\nContent-Length: 5\r\n\r\n",
      "POST /x HTTP/1.1\r\nContent-Length: -5\r\n\r\n",
      "POST /x HTTP/1.1\r\nContent-Length: 12a\r\n\r\n",
      "POST /x HTTP/1.1\r\nContent-Length: 99999999999\r\n\r\n",
      "POST /x HTTP/1.1\r\nContent-Length:\r\n\r\n",
      "POST /x HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n",
      "GET / HTTP/1.1\r\nno colon here\r\n\r\n",
      "GET / HTTP/1.1\r\n: empty name\r\n\r\n",
      "GET / HTTP/1.1\r\nHost: a\rb\r\n\r\n",
      "GET / HTTP/1.1\nHost: x\r\n\r\n",                       // bare LF
      "GET / HTTP/1.1\r\nHost: 192.168.4.1\x01evil\r\n\r\n",  // control byte
      "GET / HTTP/1.1\r\nContent-Length : 5\r\n\r\n",          // space before ':'
      "GET / HTTP/1.1\r\nX: a\r\n folded\r\n\r\n",           // continuation line
      "GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n",        // duplicate Host
      "POST /x HTTP/1.1\r\nOrigin: a\r\nOrigin: b\r\n\r\n",  // duplicate Origin
  };
  for (const char* b : bad) {
    TEST_ASSERT_EQUAL_MESSAGE(int(pet::HeadParse::Bad), int(parse(b, h)), b);
  }
}

void test_head_nul_and_boundaries() {
  pet::HttpHead h;
  static const char kNul[] = "GET /x HTTP/1.1\r\nHost: 192.168.4.1\0evil\r\n\r\n";
  std::string nul(kNul, sizeof(kNul) - 1);
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Bad), int(parse(nul, h)));
  std::string head = "GET / HTTP/1.1\r\nX: ";
  std::string exact = head + std::string(pet::kHttpMaxHead - head.size() - 4, 'x') + "\r\n\r\n";
  TEST_ASSERT_EQUAL(pet::kHttpMaxHead, exact.size());
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse(exact, h)));  // exactly at the cap
  TEST_ASSERT_EQUAL(pet::kHttpMaxHead, h.headLen);
  std::string withBody = "POST /x HTTP/1.1\r\nHoSt:\t192.168.4.1\t\r\nCONTENT-type: TEXT/Plain ;x=1\r\n\r\nbodybytes";
  TEST_ASSERT_EQUAL(int(pet::HeadParse::Ok), int(parse(withBody, h)));
  TEST_ASSERT_EQUAL(withBody.size() - 9, h.headLen);
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", h.host);
  TEST_ASSERT_EQUAL_STRING("text/plain", h.contentType);
}

}  // namespace

void run_http_head_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_head_post_fields);
  RUN_TEST(test_head_get_query_and_defaults);
  RUN_TEST(test_head_need_more_and_too_big);
  RUN_TEST(test_head_rejects_bad_input);
  RUN_TEST(test_head_nul_and_boundaries);
}
