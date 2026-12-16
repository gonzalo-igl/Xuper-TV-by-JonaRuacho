// Sonda para tests/test_proxy_route.py. Modos:
//   probe <proxy> <ca> <url>          -> imprime pais o error (exit 0/1)
//   login_checking <service.json>     -> proxy en "Checking": debe bloquear sin contactar al servidor
//   login_failed_block <service.json> -> proxy "Failed" + bloquear: debe bloquear
//   login_failed_direct <service.json>-> proxy "Failed" + directo: la solicitud llega al servidor
//   login_expired <service.json>      -> proxy verificado y vencido: va directo
#include "service.hpp"
#include "temporary_proxy.hpp"
#include <iostream>
#include <string>
int main(int argc,char** argv) {
    if(argc<3)return 2;
    const std::string mode=argv[1];
    if(mode=="probe"&&argc==5){
        std::string country,error;
        if(xs::probe_proxy(argv[2],argv[3],argv[4],country,error)){std::cout<<country<<"\n";return 0;}
        std::cout<<"ERROR "<<error<<"\n";return 1;
    }
    auto& p=xs::temporary_proxy;
    const std::string proxy="socks5h://127.0.0.1:9";
    if(mode=="login_checking"){p.configure(proxy,90);p.begin_check();}
    else if(mode=="login_failed_block"||mode=="login_failed_direct"){
        p.configure(proxy,90,{},mode=="login_failed_block");const auto t=p.begin_check();p.finish_check(t,false,"","x");
    }else if(mode=="login_expired"){
        p.configure(proxy,1);const auto t=p.begin_check();
        p.finish_check(t,true,"US","",xs::TemporaryProxy::Clock::now()-std::chrono::seconds(5));
    }else return 2;
    auto result=xs::service_login(argv[2],"demo@example.invalid","test-password");
    std::cout<<result.status<<"\n";
    return 0;
}
