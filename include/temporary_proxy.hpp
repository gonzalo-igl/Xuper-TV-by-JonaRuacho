#pragma once
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace xs {
// Estados visibles del proxy temporal. "Verified" significa que una consulta
// real hecha A TRAVES del proxy devolvio un pais de salida aceptable; no
// garantiza que otros servicios, DNS o libmpv usen esa misma ruta.
enum class ProxyState { NotConfigured, Configured, Checking, Verified, Failed, Expired, Disabled };

// Decision para una solicitud nueva: usar `address`, bloquearla o ir directo.
struct ProxyRoute { std::string address; bool block=false; };

// Controls routing of new service requests only; it does not control a VPN.
class TemporaryProxy {
public:
    using Clock=std::chrono::steady_clock;
private:
    std::mutex mutex_;
    std::string address_, country_, message_;
    std::vector<std::string> countries_;
    bool block_on_failure_=true;
    ProxyState state_=ProxyState::NotConfigured;
    Clock::time_point until_{};
    int seconds_=90;
    unsigned generation_=0;

    ProxyState state_locked(Clock::time_point now) {
        if(state_==ProxyState::Verified && now>=until_) state_=ProxyState::Expired;
        return state_;
    }
    static bool valid_country(const std::string& c) {
        return c.size()==2 && c[0]>='A'&&c[0]<='Z' && c[1]>='A'&&c[1]<='Z';
    }
public:
    // `countries`: codigos ISO de 2 letras aceptados como salida (vacio = cualquiera).
    // `block_on_failure`: si el proxy falla, bloquear solicitudes (true) o ir directo.
    bool configure(const std::string& address, int seconds, std::vector<std::string> countries={}, bool block_on_failure=true) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto scheme_end=address.find("://");
        if((address.rfind("http://",0)!=0 && address.rfind("socks5h://",0)!=0) ||
            address.find_first_of("@/?# \t\r\n",scheme_end+3)!=std::string::npos ||
            address.size()>255 || address.find(':',scheme_end+3)==std::string::npos ||
            seconds<1 || seconds>600 || countries.size()>8) return false;
        for(const auto& c:countries) if(!valid_country(c)) return false;
        address_=address; seconds_=seconds; countries_=std::move(countries);
        block_on_failure_=block_on_failure; state_=ProxyState::Configured;
        country_.clear(); message_.clear(); until_={}; ++generation_; return true;
    }
    bool configured() { std::lock_guard<std::mutex> lock(mutex_); return !address_.empty(); }
    // Empieza una comprobacion. Devuelve un token (0 = no configurado) que debe
    // pasarse a finish_check; resultados de comprobaciones obsoletas se ignoran.
    unsigned begin_check() {
        std::lock_guard<std::mutex> lock(mutex_);
        if(address_.empty()) return 0;
        state_=ProxyState::Checking; country_.clear(); message_.clear(); until_={};
        return ++generation_;
    }
    std::string address() { std::lock_guard<std::mutex> lock(mutex_); return address_; }
    std::vector<std::string> countries() { std::lock_guard<std::mutex> lock(mutex_); return countries_; }
    // El plazo de `seconds` empieza AQUI, al verificar, no al iniciar la app.
    void finish_check(unsigned token, bool ok, const std::string& country, const std::string& message, Clock::time_point now=Clock::now()) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(token==0 || token!=generation_ || state_!=ProxyState::Checking) return;
        country_=country; message_=message;
        if(!ok) { state_=ProxyState::Failed; return; }
        if(!countries_.empty()) {
            bool allowed=false; for(const auto& c:countries_) allowed|=(c==country);
            if(!allowed) { state_=ProxyState::Failed; message_="Salida en "+country+", fuera de los paises permitidos."; return; }
        }
        state_=ProxyState::Verified; until_=now+std::chrono::seconds(seconds_);
    }
    void stop() {
        std::lock_guard<std::mutex> lock(mutex_);
        if(address_.empty()) return;
        state_=ProxyState::Disabled; until_={}; ++generation_;
    }
    ProxyState state(Clock::time_point now=Clock::now()) { std::lock_guard<std::mutex> lock(mutex_); return state_locked(now); }
    int seconds_left(Clock::time_point now=Clock::now()) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(state_locked(now)!=ProxyState::Verified) return 0;
        return static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(until_-now).count())+1;
    }
    std::string country() { std::lock_guard<std::mutex> lock(mutex_); return country_; }
    std::string message() { std::lock_guard<std::mutex> lock(mutex_); return message_; }
    // Ruta de una solicitud nueva. Durante la comprobacion se bloquea para que
    // nada salga directo mientras el usuario espera la VPN; tras un fallo se
    // bloquea o va directo segun `block_on_failure`. Vencido/desactivado: directo.
    ProxyRoute route(Clock::time_point now=Clock::now()) {
        std::lock_guard<std::mutex> lock(mutex_);
        switch(state_locked(now)) {
            case ProxyState::Verified: return {address_,false};
            case ProxyState::Checking: return {"",true};
            case ProxyState::Failed: return {"",block_on_failure_};
            default: return {"",false};
        }
    }
};
inline TemporaryProxy temporary_proxy;

// Consulta el pais de salida a traves del proxy. Implementada en service.cpp.
bool probe_proxy(const std::string& proxy,const std::string& ca_file,const std::string& url,std::string& country,std::string& error);
}
