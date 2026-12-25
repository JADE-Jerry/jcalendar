#include "display_driver.h"

#include "wiring.h"

template<typename Driver>
static GxEPD2_GFX* createDisplay() {
    return new GxEPD2_3C<Driver, Driver::HEIGHT>(Driver(SPI_CS, SPI_DC, SPI_RST, SPI_BUSY));
}

GxEPD2_GFX* display_driver_create(const String& driver) {
    if (driver == "z15") return createDisplay<GxEPD2_420c>();
    if (driver == "z21") return createDisplay<GxEPD2_420c_Z21>();
    if (driver == "z98") return createDisplay<GxEPD2_420c_GDEY042Z98>();
    return createDisplay<GxEPD2_420c_1680>();
}
