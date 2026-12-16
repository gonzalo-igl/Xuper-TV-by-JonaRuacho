#include "temporary_proxy.hpp"
#include <cassert>
#include <chrono>
#include <thread>
int main() {
    xs::TemporaryProxy proxy;
    assert(!proxy.start());
    assert(!proxy.configure("socks5://192.168.1.2:1080",90));
    assert(!proxy.configure("http://user:pass@192.168.1.2:8080",90));
    assert(!proxy.configure("http://192.168.1.2:8080/path",90));
    assert(!proxy.configure("http://192.168.1.2:8080",0));
    assert(proxy.configure("socks5h://192.168.1.2:1080",1));
    assert(proxy.start());
    assert(proxy.active_address()=="socks5h://192.168.1.2:1080");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    assert(proxy.active_address().empty());
    assert(proxy.start());
    proxy.stop();
    assert(proxy.active_address().empty());
}
