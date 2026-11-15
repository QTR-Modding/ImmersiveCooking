vcpkg_download_distfile(HEADER
    URLS "https://raw.githubusercontent.com/MissCorruption/QuickLootIE/43baf0cc4d44fdcb89482d10050106d38f6595ae/include/QuickLootAPI.h"
    FILENAME "QuickLootIE-43baf0cc-QuickLootAPI.h"
    SHA512 00ab8c468c0e8240d355368bb54bcdee4e57ee7adb4bd64cfcfa4a06e062b2822d144b725407b9638a6adaa567344b062323293970f9c8734da520f1ec396345
)

file(INSTALL "${HEADER}" DESTINATION "${CURRENT_PACKAGES_DIR}/include" RENAME "QuickLootAPI.h")
vcpkg_install_copyright(FILE_LIST "${HEADER}")
