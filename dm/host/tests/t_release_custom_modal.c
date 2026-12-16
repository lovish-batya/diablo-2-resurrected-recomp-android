/* Exercise the real Android release modal gate without a guest or device. */
#include "../dm_cursor.c"

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main(void) {
    uint64_t root[32] = {0}, panel[32] = {0}, leaf[32] = {0};
    uint64_t children[] = {(uintptr_t)panel}, contents[] = {(uintptr_t)leaf};
    root[11] = (uintptr_t)children; root[12] = 1;
    panel[1] = (uintptr_t)"ConfirmationModal";
    panel[10] = 0x101; panel[11] = (uintptr_t)contents; panel[12] = 1;
    leaf[10] = 0x101;
    REQUIRE(dm_ui_custom_category_blocked((uintptr_t)root));
    leaf[10] = 0;
    REQUIRE(!dm_ui_custom_category_blocked((uintptr_t)root));
    leaf[10] = 0x101; panel[10] = 0;
    REQUIRE(!dm_ui_custom_category_blocked((uintptr_t)root));
    panel[10] = 0x101; panel[1] = (uintptr_t)"ButtonBindingModal";
    REQUIRE(dm_ui_custom_category_blocked((uintptr_t)root));
    panel[1] = (uintptr_t)"SaveIndicatorPanel";
    REQUIRE(!dm_ui_custom_category_blocked((uintptr_t)root));
    puts("PASS Android release category modal gate");
    return 0;
}
