cmake_minimum_required(VERSION 3.20)
project(FiestaClientLogin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(FiestaClientCore STATIC
    accountframework.cpp
    accountframenet.cpp
    launchoptions.cpp
    twloginidentity.cpp
    loginworldnetframework.cpp
    charselectnet.cpp
    zoneloginnetframework.cpp
    GameFrameWork.cpp
    netmgr.cpp
    ../../src/Protocol/FrameCodec.cpp
    ../../src/Protocol/TW2012/LoginPackets.cpp
    ../../src/Protocol/TW2012/XorCipher.cpp
)

target_include_directories(FiestaClientCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src"
)

if(MSVC)
    target_compile_options(FiestaClientCore PRIVATE /W4)
else()
    target_compile_options(FiestaClientCore PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(AccountFrameWorkTests tests/accountframeworktests.cpp)
target_link_libraries(AccountFrameWorkTests PRIVATE FiestaClientCore)
add_executable(LoginWorldNetFrameWorkTests tests/loginworldnetframeworktests.cpp)
target_link_libraries(LoginWorldNetFrameWorkTests PRIVATE FiestaClientCore)
add_executable(LoginWorldGameTimeTests tests/loginworldgametimetests.cpp)
target_link_libraries(LoginWorldGameTimeTests PRIVATE FiestaClientCore)
add_executable(NetMgrTests tests/netmgrtests.cpp)
target_link_libraries(NetMgrTests PRIVATE FiestaClientCore)
add_executable(CharSelectNetTests tests/charselectnettests.cpp)
target_link_libraries(CharSelectNetTests PRIVATE FiestaClientCore)
add_executable(ZoneLoginNetFrameWorkTests tests/zoneloginnetframeworktests.cpp)
target_link_libraries(ZoneLoginNetFrameWorkTests PRIVATE FiestaClientCore)
add_executable(LaunchOptionsTests tests/launchoptionstests.cpp)
target_link_libraries(LaunchOptionsTests PRIVATE FiestaClientCore)
add_executable(TwLoginIdentityTests tests/twloginidentitytests.cpp)
target_link_libraries(TwLoginIdentityTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkTests tests/gameframeworktests.cpp)
target_link_libraries(GameFrameWorkTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkTargetTests tests/gameframeworktargettests.cpp)
target_link_libraries(GameFrameWorkTargetTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkAbStateTests tests/gameframeworkabstatetests.cpp)
target_link_libraries(GameFrameWorkAbStateTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkSkillTests tests/gameframeworkskilltests.cpp)
target_link_libraries(GameFrameWorkSkillTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkDamageTests tests/gameframeworkdamagetests.cpp)
target_link_libraries(GameFrameWorkDamageTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkItemTests tests/gameframeworkitemtests.cpp)
target_link_libraries(GameFrameWorkItemTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkNpcTests tests/gameframeworknpctests.cpp)
target_link_libraries(GameFrameWorkNpcTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkShopTests tests/gameframeworkshoptests.cpp)
target_link_libraries(GameFrameWorkShopTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkBattleAbStateTests tests/gameframeworkbattleabstatetests.cpp)
target_link_libraries(GameFrameWorkBattleAbStateTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkMovementTests tests/gameframeworkmovementtests.cpp)
target_link_libraries(GameFrameWorkMovementTests PRIVATE FiestaClientCore)
add_executable(GameFrameWorkEmoticonTests tests/gameframeworkemoticontests.cpp)
target_link_libraries(GameFrameWorkEmoticonTests PRIVATE FiestaClientCore)
add_executable(Tw2012ShnChecksumTests
    tests/tw2012shnchecksumtests.cpp
    tests/live/tw2012shnchecksum.cpp
)
target_link_libraries(Tw2012ShnChecksumTests PRIVATE FiestaClientCore)

if(WIN32)
    add_executable(Tw2012ClientLiveProbe
        tests/live/tw2012clientlive.cpp
        tests/live/tw2012shnchecksum.cpp
        ../../src/Net/WinSockRuntime.cpp
        ../../src/Net/TcpConnection.cpp
        ../../src/Net/TcpClient.cpp
    )
    target_link_libraries(Tw2012ClientLiveProbe PRIVATE FiestaClientCore ws2_32)
    target_include_directories(Tw2012ClientLiveProbe PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tests"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../src"
    )
    target_compile_options(Tw2012ClientLiveProbe PRIVATE /W4)
endif()

if(MSVC)
    target_compile_options(AccountFrameWorkTests PRIVATE /W4)
    target_compile_options(LoginWorldNetFrameWorkTests PRIVATE /W4)
    target_compile_options(LoginWorldGameTimeTests PRIVATE /W4)
    target_compile_options(NetMgrTests PRIVATE /W4)
    target_compile_options(CharSelectNetTests PRIVATE /W4)
    target_compile_options(ZoneLoginNetFrameWorkTests PRIVATE /W4)
    target_compile_options(LaunchOptionsTests PRIVATE /W4)
    target_compile_options(TwLoginIdentityTests PRIVATE /W4)
    target_compile_options(GameFrameWorkTests PRIVATE /W4)
    target_compile_options(GameFrameWorkTargetTests PRIVATE /W4)
    target_compile_options(GameFrameWorkAbStateTests PRIVATE /W4)
    target_compile_options(GameFrameWorkSkillTests PRIVATE /W4)
    target_compile_options(GameFrameWorkDamageTests PRIVATE /W4)
    target_compile_options(GameFrameWorkItemTests PRIVATE /W4)
    target_compile_options(GameFrameWorkNpcTests PRIVATE /W4)
    target_compile_options(GameFrameWorkShopTests PRIVATE /W4)
    target_compile_options(GameFrameWorkBattleAbStateTests PRIVATE /W4)
    target_compile_options(GameFrameWorkMovementTests PRIVATE /W4)
    target_compile_options(GameFrameWorkEmoticonTests PRIVATE /W4)
    target_compile_options(Tw2012ShnChecksumTests PRIVATE /W4)
else()
    target_compile_options(AccountFrameWorkTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(LoginWorldNetFrameWorkTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(LoginWorldGameTimeTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(NetMgrTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(CharSelectNetTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(ZoneLoginNetFrameWorkTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(LaunchOptionsTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(TwLoginIdentityTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkTargetTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkAbStateTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkSkillTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkDamageTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkItemTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkNpcTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkShopTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkBattleAbStateTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkMovementTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(GameFrameWorkEmoticonTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    target_compile_options(Tw2012ShnChecksumTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_test(NAME AccountFrameWorkTests COMMAND AccountFrameWorkTests)
add_test(NAME LoginWorldNetFrameWorkTests COMMAND LoginWorldNetFrameWorkTests)
add_test(NAME LoginWorldGameTimeTests COMMAND LoginWorldGameTimeTests)
add_test(NAME NetMgrTests COMMAND NetMgrTests)
add_test(NAME CharSelectNetTests COMMAND CharSelectNetTests)
add_test(NAME ZoneLoginNetFrameWorkTests COMMAND ZoneLoginNetFrameWorkTests)
add_test(NAME LaunchOptionsTests COMMAND LaunchOptionsTests)
add_test(NAME TwLoginIdentityTests COMMAND TwLoginIdentityTests)
add_test(NAME GameFrameWorkTests COMMAND GameFrameWorkTests)
add_test(NAME GameFrameWorkTargetTests COMMAND GameFrameWorkTargetTests)
add_test(NAME GameFrameWorkAbStateTests COMMAND GameFrameWorkAbStateTests)
add_test(NAME GameFrameWorkSkillTests COMMAND GameFrameWorkSkillTests)
add_test(NAME GameFrameWorkDamageTests COMMAND GameFrameWorkDamageTests)
add_test(NAME GameFrameWorkItemTests COMMAND GameFrameWorkItemTests)
add_test(NAME GameFrameWorkNpcTests COMMAND GameFrameWorkNpcTests)
add_test(NAME GameFrameWorkShopTests COMMAND GameFrameWorkShopTests)
add_test(NAME GameFrameWorkBattleAbStateTests COMMAND GameFrameWorkBattleAbStateTests)
add_test(NAME GameFrameWorkMovementTests COMMAND GameFrameWorkMovementTests)
add_test(NAME GameFrameWorkEmoticonTests COMMAND GameFrameWorkEmoticonTests)
add_test(NAME Tw2012ShnChecksumTests COMMAND Tw2012ShnChecksumTests)
