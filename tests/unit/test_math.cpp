#include <catch2/catch_all.hpp>
#include "math/math.hpp"

using namespace rt::math;

TEST_CASE("Vec3 operations", "[math]") {
    Vec3 v1(1, 2, 3);
    Vec3 v2(4, 5, 6);

    SECTION("Addition") {
        Vec3 res = v1 + v2;
        REQUIRE(res.x() == 5);
        REQUIRE(res.y() == 7);
        REQUIRE(res.z() == 9);
    }

    SECTION("Dot product") {
        float d = dot(v1, v2);
        REQUIRE(d == (1*4 + 2*5 + 3*6));
    }

    SECTION("Cross product") {
        Vec3 c = cross(Vec3(1,0,0), Vec3(0,1,0));
        REQUIRE(c.x() == 0);
        REQUIRE(c.y() == 0);
        REQUIRE(c.z() == 1);
    }

    SECTION("Length") {
        Vec3 v(0, 3, 4);
        REQUIRE(v.length() == 5);
    }
}

TEST_CASE("Reflect and refract", "[math]") {
    SECTION("Reflect") {
        Vec3 v(1, -1, 0);
        Vec3 n(0, 1, 0);
        Vec3 r = reflect(v, n);
        REQUIRE(r.x() == 1);
        REQUIRE(r.y() == 1);
        REQUIRE(r.z() == 0);
    }
}
