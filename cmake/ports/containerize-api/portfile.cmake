vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO QTR-Modding/Containerize
    REF 9df5ff71725dbec2f7d21bac322f1f0e3d80026a
    SHA512 a999c719b2271045e0be08d2209d06ba608d07938839729263be8e649ae9a3fe6a9565cd83081c9dfcd771e0d980d562e413fe0d1aaf4e0e19f1e68256fe86c6
    HEAD_REF main
)

file(INSTALL "${SOURCE_PATH}/include/API.h" DESTINATION "${CURRENT_PACKAGES_DIR}/include/Containerize")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
