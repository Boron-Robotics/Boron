#include "security/secret_store.h"

#include <doctest/doctest.h>

using namespace boron;
using security::Kept;
using security::Secret;

// Only the store that forgets. The one of the system holds what belongs to whoever runs the tests.
TEST_CASE("A secret is kept under its name until it is replaced or removed") {
    const auto store = security::MemoryStore();
    CHECK(store->Read("a").state == Secret::State::None);
    CHECK(store->Save("a", "one") == Kept::UntilClosed);
    CHECK(store->Save("b", "two") == Kept::UntilClosed);
    CHECK(store->Read("a").state == Secret::State::Found);
    CHECK(store->Read("a").value == "one");
    store->Save("a", "three");
    CHECK(store->Read("a").value == "three");
    CHECK(store->Remove("a"));
    CHECK(store->Remove("a"));
    CHECK(store->Read("a").state == Secret::State::None);
    CHECK(store->Read("b").value == "two");
    CHECK(security::MemoryStore()->Read("b").state == Secret::State::None);
}
