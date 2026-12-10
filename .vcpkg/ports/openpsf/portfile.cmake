# For a list of common variables see https://github.com/microsoft/vcpkg/blob/master/docs/maintainers/vcpkg_common_definitions.md

# Checkout dependencies
 
vcpkg_from_github(
    OUT_SOURCE_PATH HE_SOURCE_DIR
    REPO myst6re/highly_experimental
    HEAD_REF master
    REF 7ef4e2391a4272f9fe6c32771f7a3facad69b627
    SHA512 380ca903cd2d546a883eed20290bc3168d3260fd9f339bf452ef596addac86bd1ac04672cb558c55d7d46d4f3220ef694eca078f221263db6733be406cf5ce98
)

vcpkg_from_github(
    OUT_SOURCE_PATH PSFLIB_SOURCE_DIR
    REPO myst6re/psflib
    HEAD_REF master
    REF d17c7ac29e3e72a6023d7818507f3446ee64dc5b
    SHA512 d76994b99f455ae796323f82f10b4c2b97ebb422b0d6758053cad4585cc15ed7b3fcbde39e406278ca16c7f0028b78d8eda76aaf3b2ddec26355edb6dc9cc84c
)

# Checkout this project

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_DIR
    REPO "myst6re/openpsf"
    HEAD_REF master
    REF 0f6f60029c623a39cffe1e184adc778096c95aac
    SHA512 ec8b6bb4215cb5e792366da8646491a2f7a3d1175050e496dfeb49f4eff3d71dafdb34d1ab0015390b1f603b26ee0975e815c288deedd6fa512920825bfe2427
)

# Move dependencies inside the project directory
file(COPY "${HE_SOURCE_DIR}/" DESTINATION "${SOURCE_DIR}/highly_experimental")
file(COPY "${PSFLIB_SOURCE_DIR}/" DESTINATION "${SOURCE_DIR}/psflib")

# Run CMake

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_DIR}"
    OPTIONS
        -DPSFLIB_EXTERNAL_ZLIB=ON
)
vcpkg_cmake_install()
vcpkg_copy_pdbs()
vcpkg_cmake_config_fixup(CONFIG_PATH "lib/cmake/openpsf")

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")

vcpkg_install_copyright(FILE_LIST
    "${SOURCE_DIR}/LICENSE"
    "${SOURCE_DIR}/psflib/LICENSE"
    "${SOURCE_DIR}/highly_experimental/LICENSE.TXT"
    "${SOURCE_DIR}/openbios-he/LICENSE-OpenBIOS"
)
