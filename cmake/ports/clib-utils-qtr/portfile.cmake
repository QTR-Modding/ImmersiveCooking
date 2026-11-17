# header-only library
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO QTR-Modding/CLibUtilsQTR
    REF 396ef72aca10dc5235ec49a29e37d72a6f42d734
    SHA512 0bc9aca0d24d51c7f648b885aa64e4bf9e419227f702bcf86b8ee4083aae2d29b958eaee1176eaa36d460304662946dd691667b4a14c42dab2822574b3d7484b
    HEAD_REF main
)

# Install codes
set(CLibUtilsQTR_SOURCE	${SOURCE_PATH}/include/CLibUtilsQTR)
file(INSTALL ${CLibUtilsQTR_SOURCE} DESTINATION ${CURRENT_PACKAGES_DIR}/include)
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")