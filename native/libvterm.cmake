include(FetchContent)
# CI shares the verified source archive across build trees. Keep extracted files per build.
if(NOT "$ENV{GITHUB_WORKSPACE}" STREQUAL "")
    # FetchContent writes this path into a second CMake file, where backslashes are escapes.
    string(REPLACE "\\" "/" libvterm_workspace "$ENV{GITHUB_WORKSPACE}")
    set(libvterm_download DOWNLOAD_DIR "${libvterm_workspace}/out/libvterm")
endif()
FetchContent_Declare(libvterm URL https://www.leonerd.org.uk/code/libvterm/libvterm-0.3.3.tar.gz
    ${libvterm_download}
    URL_HASH SHA256=09156f43dd2128bd347cbeebe50d9a571d32c64e0cf18d211197946aff7226e0 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(libvterm)
