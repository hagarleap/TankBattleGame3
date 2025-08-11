#pragma once
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <cassert>
#include "../common/AbstractGameManager.h"

class GMRegistrar {
    struct GMEntry {
        std::string so_name;
        GameManagerFactory factory; // std::function<std::unique_ptr<AbstractGameManager>(bool)>
        explicit GMEntry(std::string n) : so_name(std::move(n)) {}
        void setFactory(GameManagerFactory&& f) {
            assert(factory == nullptr);
            factory = std::move(f);
        }
        bool hasFactory() const { return factory != nullptr; }
        const std::string& name() const { return so_name; }
    };
    std::vector<GMEntry> gms;
    static GMRegistrar registrar;
public:
    static GMRegistrar& get() { return registrar; }
    void createEntry(const std::string& so_base_name) { gms.emplace_back(so_base_name); }
    void addFactoryToLast(GameManagerFactory&& f) { gms.back().setFactory(std::move(f)); }
    void validateLast() {
        const auto& last = gms.back();
        if (!last.hasFactory() || last.name().empty()) throw last.name();
    }
    void removeLast() { gms.pop_back(); }
    auto begin() const { return gms.begin(); }
    auto end()   const { return gms.end(); }
    size_t count() const { return gms.size(); }
    void clear() { gms.clear(); }
};
