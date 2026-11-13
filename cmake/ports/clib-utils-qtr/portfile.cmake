# header-only library
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO QTR-Modding/CLibUtilsQTR
    REF 51d8e42e5178c46ec82f6445cbd09e2d87eed6e1
    SHA512 b3d122674478a5e20ca06bc88e5f61078544349d16cac401bf62b9c8d0ceb1c65a109d3cad6c908d0bed034bf1d94a875234261879850c3dcc29278eda5e506c
    HEAD_REF main
)

# Install codes
set(CLibUtilsQTR_SOURCE	${SOURCE_PATH}/include/CLibUtilsQTR)
file(INSTALL ${CLibUtilsQTR_SOURCE} DESTINATION ${CURRENT_PACKAGES_DIR}/include)
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")