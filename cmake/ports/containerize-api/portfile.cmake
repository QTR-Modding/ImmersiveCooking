vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO QTR-Modding/Containerize
    REF dfaf1ed165f31c02832d0ba5a7b621883dda6c70
    SHA512 c69b03c66c381ea6c736bc703d5e9af8069f1dfefd5043bd650505a00d571252287aeae80c5cd3f4cb3d228ab35bcdf3e95fa387fa06f9e852b8b9b4912ca3e0
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/API.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include/Containerize")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
