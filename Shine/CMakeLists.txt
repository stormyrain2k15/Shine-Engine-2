cmake_minimum_required(VERSION 3.28)
project(Shine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(SHINE_BUILD_TESTS "Build Shine tests" ON)

add_library(ShineCommon INTERFACE)
target_include_directories(ShineCommon INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineCommon INTERFACE cxx_std_20)

add_library(ShineProtocol STATIC
    src/Protocol/FrameCodec.cpp
    src/Protocol/TW2012/XorCipher.cpp
    src/Protocol/TW2012/LoginPackets.cpp
    src/Protocol/TW2012/CharacterLoginPackets.cpp
    src/Protocol/TW2012/CharacterDataPackets.cpp
    src/Protocol/TW2012/AvatarPackets.cpp
    src/Protocol/TW2012/ZonePackets.cpp
    src/Protocol/TW2012/GameplayPackets.cpp
    src/Protocol/TW2012/ItemDbPackets.cpp
    src/Protocol/TW2012/ItemDbReplyValidation.cpp
    src/Protocol/TW2012/BriefInfoPackets.cpp
    src/Protocol/TW2012/NpcMenuPackets.cpp
    src/Protocol/TW2012/ZoneS2SPackets.cpp
    src/Protocol/TW2012/S2SPackets.cpp
    src/Protocol/TW2012/S2SCaptureTrace.cpp
    src/Protocol/TW2012/TW2012InboundFrameStream.cpp
    src/Protocol/TW2012/RetailZoneOracleBridge.cpp
)
target_link_libraries(ShineProtocol PUBLIC ShineCommon)
target_include_directories(ShineProtocol PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineProtocol PUBLIC cxx_std_20)

add_library(ShineTW2012Data STATIC
    src/TW2012/Data/ShnTable.cpp
    src/TW2012/Data/WorldText.cpp
    src/TW2012/Data/SpawnData.cpp
    src/TW2012/Data/WorldSpawnCatalog.cpp
    src/TW2012/Data/NpcCommerceCatalog.cpp
    src/TW2012/Data/NpcDialogCatalog.cpp
    src/TW2012/Data/ZoneOwnershipCatalog.cpp
    src/TW2012/Data/ZoneContentCatalog.cpp
)
target_link_libraries(ShineTW2012Data PUBLIC ShineCommon)
target_include_directories(ShineTW2012Data PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012Data PUBLIC cxx_std_20)

add_library(ShineLoginCore STATIC
    src/Login/LoginSession.cpp
)
target_link_libraries(ShineLoginCore PUBLIC ShineCommon ShineProtocol)
target_include_directories(ShineLoginCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineLoginCore PUBLIC cxx_std_20)

add_library(ShineTW2012LoginCore STATIC
    src/TW2012/Login/Session.cpp
    src/TW2012/Login/Config.cpp
    src/TW2012/Login/WorldManagerS2SSession.cpp
)
target_link_libraries(ShineTW2012LoginCore PUBLIC ShineCommon ShineProtocol)
target_include_directories(ShineTW2012LoginCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012LoginCore PUBLIC cxx_std_20)

add_library(ShineTW2012WorldCore STATIC
    src/TW2012/WorldManager/Config.cpp
    src/TW2012/WorldManager/TransferRegistry.cpp
    src/TW2012/WorldManager/ZoneTransferRegistry.cpp
    src/TW2012/WorldManager/CharacterRepository.cpp
    src/TW2012/WorldManager/CharacterServiceHandshake.cpp
    src/TW2012/WorldManager/AvatarCreateBridge.cpp
    src/TW2012/WorldManager/CharacterLoginBridge.cpp
)
target_link_libraries(ShineTW2012WorldCore PUBLIC ShineCommon ShineProtocol)
target_include_directories(ShineTW2012WorldCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012WorldCore PUBLIC cxx_std_20)

add_library(ShineTW2012CharacterCore STATIC
    src/TW2012/CharacterService/Config.cpp
    src/TW2012/CharacterService/S2SSession.cpp
    src/TW2012/CharacterService/AvatarListHandler.cpp
    src/TW2012/CharacterService/DefaultCharacterData.cpp
    src/TW2012/CharacterService/AvatarCreateHandler.cpp
    src/TW2012/CharacterService/ItemDbHandler.cpp
)
target_link_libraries(ShineTW2012CharacterCore PUBLIC ShineCommon ShineProtocol)
target_include_directories(ShineTW2012CharacterCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012CharacterCore PUBLIC cxx_std_20)

add_library(ShineTW2012GameLogCore STATIC
    src/TW2012/GameLogService/Config.cpp
    src/TW2012/GameLogService/S2SSession.cpp
)
target_link_libraries(ShineTW2012GameLogCore PUBLIC ShineCommon ShineProtocol)
target_include_directories(ShineTW2012GameLogCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012GameLogCore PUBLIC cxx_std_20)

add_library(ShineTW2012ZoneCore STATIC
    src/TW2012/Zone/Config.cpp
    src/TW2012/Zone/CharacterServiceHandshake.cpp
    src/TW2012/Zone/MapLoginParameterData.cpp
    src/TW2012/Zone/MidBootstrapSession.cpp
    src/TW2012/Zone/MidMapCatalog.cpp
    src/TW2012/Zone/NpcInteractionState.cpp
    src/TW2012/Zone/NpcMerchantMenu.cpp
    src/TW2012/Zone/PlayerInventoryState.cpp
    src/TW2012/Zone/PlayerItemTransactions.cpp
    src/TW2012/Zone/PlayerSession.cpp
    src/TW2012/Zone/ShnFileChecksum.cpp
    src/TW2012/Zone/WorldInteraction.cpp
    src/TW2012/Zone/WorldVisibility.cpp
)
target_link_libraries(ShineTW2012ZoneCore PUBLIC ShineCommon ShineProtocol ShineTW2012Data)
target_include_directories(ShineTW2012ZoneCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012ZoneCore PUBLIC cxx_std_20)

add_library(ShineOdbc STATIC
    src/Persistence/OdbcEnvironment.cpp
)
target_link_libraries(ShineOdbc PUBLIC ShineCommon)
target_include_directories(ShineOdbc PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineOdbc PUBLIC cxx_std_20)
if(WIN32)
    target_link_libraries(ShineOdbc PRIVATE odbc32)
else()
    target_link_libraries(ShineOdbc PRIVATE odbc)
endif()

add_library(ShinePersistence STATIC
    src/Persistence/SqlServerAccountRepository.cpp
)
target_link_libraries(ShinePersistence PUBLIC ShineCommon ShineOdbc)
target_include_directories(ShinePersistence PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShinePersistence PUBLIC cxx_std_20)

add_library(ShineTW2012LoginPersistence STATIC
    src/TW2012/Login/SqlServerAccountRepository.cpp
)
target_link_libraries(ShineTW2012LoginPersistence PUBLIC
    ShineCommon
    ShineProtocol
    ShineTW2012LoginCore
    ShineOdbc
)
target_include_directories(ShineTW2012LoginPersistence PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012LoginPersistence PUBLIC cxx_std_20)

add_library(ShineTW2012WorldPersistence STATIC
    src/TW2012/WorldManager/SqlServerCharacterRepository.cpp
)
target_link_libraries(ShineTW2012WorldPersistence PUBLIC
    ShineCommon
    ShineProtocol
    ShineTW2012WorldCore
    ShineOdbc
)
target_include_directories(ShineTW2012WorldPersistence PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012WorldPersistence PUBLIC cxx_std_20)

add_library(ShineTW2012CharacterPersistence STATIC
    src/TW2012/CharacterService/SqlServerCharacterRepository.cpp
    src/TW2012/CharacterService/SqlServerCharacterState.cpp
    src/TW2012/CharacterService/SqlServerItemState.cpp
)
target_link_libraries(ShineTW2012CharacterPersistence PUBLIC
    ShineCommon
    ShineProtocol
    ShineTW2012CharacterCore
    ShineOdbc
)
target_include_directories(ShineTW2012CharacterPersistence PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(ShineTW2012CharacterPersistence PUBLIC cxx_std_20)

if(WIN32)
    add_library(ShineNet STATIC
        src/Net/WinSockRuntime.cpp
        src/Net/TcpConnection.cpp
        src/Net/TcpServer.cpp
        src/Net/TcpClient.cpp
    )
    target_link_libraries(ShineNet PUBLIC ShineCommon PRIVATE ws2_32)
    target_include_directories(ShineNet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_features(ShineNet PUBLIC cxx_std_20)

    add_executable(ShineTw2012Login
        src/TW2012/Login/WorldControlHub.cpp
        src/TW2012/Login/WorldManagerS2SHub.cpp
        src/TW2012/Login/Server.cpp
        src/TW2012/Login/main.cpp
    )
    target_link_libraries(ShineTw2012Login PRIVATE
        ShineCommon
        ShineProtocol
        ShineTW2012LoginCore
        ShineTW2012LoginPersistence
        ShineNet
    )
    target_compile_features(ShineTw2012Login PRIVATE cxx_std_20)

    add_executable(ShineTw2012WorldManager
        src/TW2012/WorldManager/LoginControlClient.cpp
        src/TW2012/WorldManager/CharacterServiceClient.cpp
        src/TW2012/WorldManager/Server.cpp
        src/TW2012/WorldManager/main.cpp
    )
    target_link_libraries(ShineTw2012WorldManager PRIVATE
        ShineCommon
        ShineProtocol
        ShineTW2012WorldCore
        ShineNet
    )
    target_compile_features(ShineTw2012WorldManager PRIVATE cxx_std_20)

    add_executable(ShineTw2012CharacterService
        src/TW2012/CharacterService/Server.cpp
        src/TW2012/CharacterService/main.cpp
    )
    target_link_libraries(ShineTw2012CharacterService PRIVATE
        ShineCommon
        ShineProtocol
        ShineTW2012CharacterCore
        ShineTW2012CharacterPersistence
        ShineNet
    )
    target_compile_features(ShineTw2012CharacterService PRIVATE cxx_std_20)

    add_executable(ShineTw2012GameLog
        src/TW2012/GameLogService/Server.cpp
        src/TW2012/GameLogService/main.cpp
    )
    target_link_libraries(ShineTw2012GameLog PRIVATE
        ShineCommon
        ShineProtocol
        ShineTW2012GameLogCore
        ShineNet
    )
    target_compile_features(ShineTw2012GameLog PRIVATE cxx_std_20)

    add_executable(ShineTw2012Zone
        src/TW2012/Zone/WorldManagerBootstrapClient.cpp
        src/TW2012/Zone/WorldManagerClient.cpp
        src/TW2012/Zone/CharacterServiceClient.cpp
        src/TW2012/Zone/Server.cpp
        src/TW2012/Zone/main.cpp
    )
    target_link_libraries(ShineTw2012Zone PRIVATE
        ShineCommon
        ShineProtocol
        ShineTW2012ZoneCore
        ShineTW2012Data
        ShineNet
    )
    target_compile_features(ShineTw2012Zone PRIVATE cxx_std_20)

    add_executable(ShineTw2012ZoneOracleProxy
        src/TW2012/ZoneOracleProxy/main.cpp
    )
    target_link_libraries(ShineTw2012ZoneOracleProxy PRIVATE
        ShineCommon
        ShineProtocol
        ShineNet
    )
    target_compile_features(ShineTw2012ZoneOracleProxy PRIVATE cxx_std_20)
endif()

if(SHINE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
