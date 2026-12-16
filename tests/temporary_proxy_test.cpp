#include "temporary_proxy.hpp"
#include <cassert>
#include <chrono>
using namespace xs;
using namespace std::chrono_literals;
int main() {
    const auto t0=TemporaryProxy::Clock::now();
    TemporaryProxy p;
    assert(p.state(t0)==ProxyState::NotConfigured);
    assert(p.begin_check()==0);
    assert(!p.route(t0).block && p.route(t0).address.empty());
    // Direcciones y parametros invalidos.
    assert(!p.configure("socks5://192.168.1.2:1080",90));
    assert(!p.configure("http://user:pass@192.168.1.2:8080",90));
    assert(!p.configure("http://192.168.1.2:8080/path",90));
    assert(!p.configure("http://192.168.1.2:8080",0));
    assert(!p.configure("http://192.168.1.2",90));
    assert(!p.configure("http://192.168.1.2:8080",90,{"usa"}));
    assert(!p.configure("http://192.168.1.2:8080",90,{"us"}));
    assert(p.state(t0)==ProxyState::NotConfigured);

    // Ciclo completo: configurado -> comprobando (bloquea) -> verificado -> vencido.
    assert(p.configure("socks5h://192.168.1.2:1080",90,{"BR","US"}));
    assert(p.state(t0)==ProxyState::Configured && !p.route(t0).block);
    const unsigned token=p.begin_check();
    assert(token!=0 && p.state(t0)==ProxyState::Checking);
    assert(p.route(t0).block && p.route(t0).address.empty());     // sin salida directa mientras se comprueba
    p.finish_check(token,true,"US","",t0+10s);                    // el plazo empieza al verificar
    assert(p.state(t0+10s)==ProxyState::Verified && p.country()=="US");
    assert(p.route(t0+10s).address=="socks5h://192.168.1.2:1080" && !p.route(t0+10s).block);
    assert(p.seconds_left(t0+10s)==91 || p.seconds_left(t0+10s)==90);
    assert(p.state(t0+99s)==ProxyState::Verified);                // 89 s tras verificar
    assert(p.state(t0+100s)==ProxyState::Expired);                // 90 s tras verificar
    assert(!p.route(t0+100s).block && p.route(t0+100s).address.empty());
    assert(p.seconds_left(t0+100s)==0);

    // Pais fuera de la lista => fallo y bloqueo.
    const unsigned t2=p.begin_check();
    p.finish_check(t2,true,"DE","",t0);
    assert(p.state(t0)==ProxyState::Failed && p.route(t0).block);
    assert(p.message().find("DE")!=std::string::npos);

    // Fallo de red: bloquear por defecto, o ir directo si se configuro asi.
    const unsigned t3=p.begin_check();
    p.finish_check(t3,false,"","Proxy: no connect",t0);
    assert(p.state(t0)==ProxyState::Failed && p.route(t0).block);
    assert(p.configure("http://192.168.1.2:8080",90,{},false));
    const unsigned t4=p.begin_check();
    p.finish_check(t4,false,"","error",t0);
    assert(p.state(t0)==ProxyState::Failed && !p.route(t0).block && p.route(t0).address.empty());

    // Resultados obsoletos o tras desactivar se ignoran (sin salida por proxy ni estado falso).
    assert(p.configure("http://192.168.1.2:8080",60));
    const unsigned old_token=p.begin_check();
    p.stop();
    p.finish_check(old_token,true,"BR","",t0);
    assert(p.state(t0)==ProxyState::Disabled && p.route(t0).address.empty() && !p.route(t0).block);
    const unsigned t5=p.begin_check();                            // reactivar (ZR)
    const unsigned t6=p.begin_check();                            // otra comprobacion invalida la anterior
    p.finish_check(t5,true,"BR","",t0);
    assert(p.state(t0)==ProxyState::Checking);
    p.finish_check(t6,true,"BR","",t0);
    assert(p.state(t0)==ProxyState::Verified && p.country()=="BR");
    p.stop();
    assert(p.state(t0)==ProxyState::Disabled && p.route(t0).address.empty());
    return 0;
}
