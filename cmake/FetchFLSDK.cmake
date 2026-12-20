# The FL Studio SDK headers belong to Image-Line. They are fetched at build time, pinned by hash,
# and kept out of this repository. They come from the public "fpsdk" crate on crates.io (the same
# files TapparSAW builds with). You can also put the files from the official SDK (Image-Line forum,
# Developer Arena) in third_party/flsdk instead.
set (JOUSIMIES_FLSDK_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/flsdk")
get_filename_component (JOUSIMIES_FLSDK_DIR "${JOUSIMIES_FLSDK_DIR}" ABSOLUTE)
if (NOT EXISTS "${JOUSIMIES_FLSDK_DIR}/fp_plugclass.h")
    file (DOWNLOAD https://static.crates.io/crates/fpsdk/fpsdk-1.0.3.crate "${CMAKE_BINARY_DIR}/fpsdk.tar.gz"
          EXPECTED_HASH SHA256=bddd75860dd531e0b277f1b6aa8bb0df702d45a3005f7ded675964e24804d4ee)
    file (ARCHIVE_EXTRACT INPUT "${CMAKE_BINARY_DIR}/fpsdk.tar.gz" DESTINATION "${CMAKE_BINARY_DIR}/fpsdk")
    file (GLOB _flsdk_files "${CMAKE_BINARY_DIR}/fpsdk/fpsdk-1.0.3/src/cxx/fp_*")
    file (COPY ${_flsdk_files} DESTINATION "${JOUSIMIES_FLSDK_DIR}")
endif()
