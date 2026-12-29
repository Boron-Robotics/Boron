#pragma once

#include "agent/connector/format.h"

#include <initializer_list>
#include <span>
#include <string_view>

namespace boron::agent {

struct Provider {
    const char* id;                      // in the settings file and in the password storage. Never change it.
    const char* name;                    // of the AI
    const char* company;
    const char* address;                 // the only one that its key is ever sent to
    const char* key_page;                // where a person gets one
    std::initializer_list<const char*> good_models;  // the first of these that there is gets chosen
    const Format& (*format)();
};

// All that Boron can connect to.
std::span<const Provider> Providers();
const Provider* FindProvider(std::string_view id);

}  // namespace boron::agent
