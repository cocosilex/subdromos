# Unit tests of the code that needs neither a window, a sound device nor a server.
FetchContent_Declare(
    doctest_source
    # Version 2.5.3
    URL https://raw.githubusercontent.com/doctest/doctest/2d0a9359a60c51affe2a9bebb1be1dca47868151/doctest/doctest.h
    URL_HASH SHA256=cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(doctest_source)

add_executable(subdromos_tests
    main.cpp
    test_credentials.cpp
    test_disk_cache.cpp
    test_page_history.cpp
    test_parsing.cpp
    test_server_url.cpp

    # Only the tested files and what they need, so that the tests build quickly.
    ../src/core/page_history.cpp
    ../src/core/library/parsing.cpp
    ../src/core/storage/cover_store.cpp
    ../src/core/storage/credentials.cpp
    ../src/core/storage/disk_cache.cpp
    ../src/core/storage/files.cpp
    ../src/net/md5.cpp
    ../src/net/subsonic_session.cpp
)

target_include_directories(subdromos_tests PRIVATE ../src)
target_include_directories(subdromos_tests SYSTEM PRIVATE ${doctest_source_SOURCE_DIR})

target_link_libraries(subdromos_tests PRIVATE
    miniaudio
    OpenSSL::Crypto
    CURL::libcurl
    nlohmann_json::nlohmann_json
)

add_test(NAME subdromos_tests COMMAND subdromos_tests)
