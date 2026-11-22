cmake_minimum_required(VERSION 3.5)
project(corto)

option(BUILD_CORTO_CODEC_UNITY "Build the unity codec shared library of corto" ON)
option(BUILD_CORTO_EXE "Build the command line binary of corto" ON)

SET(CMAKE_CXX_STANDARD 11)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
SET(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

SET(CORTO_SOURCE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/src)
SET(CORTO_HEADER_PATH ${CMAKE_CURRENT_SOURCE_DIR}/include/corto)

SET(LIB_HEADERS
	${CORTO_HEADER_PATH}/bitstream.h
	${CORTO_HEADER_PATH}/color_attribute.h
	${CORTO_HEADER_PATH}/corto.h
	${CORTO_HEADER_PATH}/cstream.h
	${CORTO_HEADER_PATH}/decoder.h
	${CORTO_HEADER_PATH}/encoder.h
	${CORTO_HEADER_PATH}/index_attribute.h
	${CORTO_HEADER_PATH}/normal_attribute.h
	${CORTO_HEADER_PATH}/point.h
	${CORTO_HEADER_PATH}/tunstall.h
	${CORTO_HEADER_PATH}/vertex_attribute.h
	${CORTO_HEADER_PATH}/zpoint.h
	${CORTO_SOURCE_PATH}/corto_codec.h)

SET(LIB_SOURCES
	${CORTO_SOURCE_PATH}/bitstream.cpp
	${CORTO_SOURCE_PATH}/color_attribute.cpp
	${CORTO_SOURCE_PATH}/cstream.cpp
	${CORTO_SOURCE_PATH}/decoder.cpp
	${CORTO_SOURCE_PATH}/encoder.cpp
	${CORTO_SOURCE_PATH}/normal_attribute.cpp
	${CORTO_SOURCE_PATH}/tunstall.cpp
	${CORTO_SOURCE_PATH}/corto_codec.cpp)

SET(EXE_SOURCE
	${CORTO_SOURCE_PATH}/main.cpp
	${CORTO_SOURCE_PATH}/meshloader.cpp
	${CORTO_SOURCE_PATH}/tinyply.cpp)

SET(EXE_HEADERS
	${CORTO_SOURCE_PATH}/meshloader.h
	${CORTO_SOURCE_PATH}/tinyply.h
	${CORTO_SOURCE_PATH}/objload.h)

SET(CORTO_DEFINITIONS "")

if(MSVC)
	add_compile_options(/nologo /W3 -D_CRT_SECURE_NO_DEPRECATE)
else()
	add_compile_options(-Wall -pedantic)
endif()

ADD_LIBRARY(corto STATIC ${LIB_SOURCES} ${LIB_HEADERS})

target_include_directories(corto PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> 
	$<INSTALL_INTERFACE:include>
)
target_include_directories(corto PRIVATE ${CORTO_HEADER_PATH})
set_target_properties     (corto PROPERTIES DEBUG_POSTFIX "d")

INSTALL(TARGETS corto
	EXPORT cortoTargets
	RUNTIME DESTINATION bin
	BUNDLE DESTINATION bin
	LIBRARY DESTINATION lib
	ARCHIVE DESTINATION lib)

INSTALL(EXPORT cortoTargets
	DESTINATION lib/cmake/corto
	NAMESPACE corto::
	FILE cortoTargets.cmake
)

include(CMakePackageConfigHelpers)
# generate the config file that includes the exports
configure_package_config_file(${CMAKE_CURRENT_SOURCE_DIR}/Config.cmake.in
	"${CMAKE_CURRENT_BINARY_DIR}/cortoConfig.cmake"
	INSTALL_DESTINATION lib/cmake/corto
	NO_SET_AND_CHECK_MACRO
	NO_CHECK_REQUIRED_COMPONENTS_MACRO
)
INSTALL(FILES
	"${CMAKE_CURRENT_BINARY_DIR}/cortoConfig.cmake"
	DESTINATION lib/cmake/corto
)

INSTALL(FILES
	${CORTO_HEADER_PATH}/bitstream.h
	${CORTO_HEADER_PATH}/color_attribute.h
	${CORTO_HEADER_PATH}/corto.h
	${CORTO_HEADER_PATH}/cstream.h
	${CORTO_HEADER_PATH}/decoder.h
	${CORTO_HEADER_PATH}/encoder.h
	${CORTO_HEADER_PATH}/index_attribute.h
	${CORTO_HEADER_PATH}/normal_attribute.h
	${CORTO_HEADER_PATH}/point.h
	${CORTO_HEADER_PATH}/tunstall.h
	${CORTO_HEADER_PATH}/vertex_attribute.h
	${CORTO_HEADER_PATH}/zpoint.h
	DESTINATION include/corto)

if (BUILD_CORTO_CODEC_UNITY)
	ADD_LIBRARY(cortocodec_unity SHARED ${LIB_SOURCES} ${LIB_HEADERS})
	target_include_directories(cortocodec_unity PUBLIC ${CORTO_HEADER_PATH})
	if (${CMAKE_CXX_COMPILER_ID} STREQUAL "GNU")
		# G++
		target_compile_options(cortocodec_unity PRIVATE -Wall -Wextra)
	elseif(${CMAKE_CXX_COMPILER_ID} STREQUAL "MSVC")
		# MSVC
		target_compile_options(cortocodec_unity PRIVATE /EHsc /MTd /W2 /c)
		# Set the DLLEXPORT variable to export symbols
		target_compile_definitions(cortocodec_unity PRIVATE WIN_EXPORT)
	endif()
endif()
if (BUILD_CORTO_EXE)
	ADD_EXECUTABLE(cortoexe ${EXE_SOURCE} ${EXE_HEADERS})
	target_include_directories(cortoexe PUBLIC ${CORTO_HEADER_PATH})
	target_link_libraries(cortoexe PUBLIC corto)
	set_target_properties(cortoexe PROPERTIES OUTPUT_NAME "corto")

	INSTALL(TARGETS cortoexe
		RUNTIME DESTINATION bin
		BUNDLE DESTINATION bin
		LIBRARY DESTINATION lib
		ARCHIVE DESTINATION lib)
endif()

include(CTest)
if (BUILD_TESTING)
	add_executable(corto_codec_tests test/codec_tests.cpp)
	target_link_libraries(corto_codec_tests PRIVATE corto)
	add_test(NAME corto_codec_tests
		COMMAND corto_codec_tests "${CMAKE_CURRENT_SOURCE_DIR}/test/avatar.crt")
endif()
