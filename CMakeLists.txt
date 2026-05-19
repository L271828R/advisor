cmake_minimum_required(VERSION 3.16)
project(advisor CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(wxWidgets REQUIRED COMPONENTS core base webview)
include(${wxWidgets_USE_FILE})

# ── Mermaid.js — downloaded once at configure time, bundled offline ───────────
set(MERMAID_JS "${CMAKE_CURRENT_SOURCE_DIR}/mermaid.min.js")
if(NOT EXISTS "${MERMAID_JS}")
    message(STATUS "Downloading mermaid.min.js (one-time — bundled into binary)…")
    file(DOWNLOAD
        "https://cdn.jsdelivr.net/npm/mermaid@10/dist/mermaid.min.js"
        "${MERMAID_JS}"
        SHOW_PROGRESS STATUS MERMAID_DL)
    list(GET MERMAID_DL 0 MERMAID_DL_CODE)
    if(NOT MERMAID_DL_CODE EQUAL 0)
        message(FATAL_ERROR "Failed to download mermaid.min.js (error ${MERMAID_DL_CODE}).\n"
            "Download manually:\n  curl -L https://cdn.jsdelivr.net/npm/mermaid@10/dist/mermaid.min.js -o \"${MERMAID_JS}\"")
    endif()
endif()

find_program(XXD xxd REQUIRED)
set(MERMAID_JS_H "${CMAKE_CURRENT_BINARY_DIR}/mermaid_js.h")
add_custom_command(
    OUTPUT  "${MERMAID_JS_H}"
    COMMAND ${XXD} -i -n mermaid_js_data "${MERMAID_JS}" > "${MERMAID_JS_H}"
    DEPENDS "${MERMAID_JS}"
    COMMENT "Embedding mermaid.min.js"
    VERBATIM)
add_custom_target(gen_mermaid_header ALL DEPENDS "${MERMAID_JS_H}")

# ── Highlight.js — downloaded once, bundled offline ───────────────────────────
set(HLJS_JS        "${CMAKE_CURRENT_SOURCE_DIR}/highlight.min.js")
set(HLJS_CSS_LIGHT "${CMAKE_CURRENT_SOURCE_DIR}/highlight-light.min.css")
set(HLJS_CSS_DARK  "${CMAKE_CURRENT_SOURCE_DIR}/highlight-dark.min.css")

foreach(_PAIR IN ITEMS
    "https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/highlight.min.js||${HLJS_JS}||highlight.min.js"
    "https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/styles/github.min.css||${HLJS_CSS_LIGHT}||highlight-light.min.css"
    "https://cdnjs.cloudflare.com/ajax/libs/highlight.js/11.9.0/styles/github-dark.min.css||${HLJS_CSS_DARK}||highlight-dark.min.css"
)
    string(REPLACE "||" ";" _P "${_PAIR}")
    list(GET _P 0 _URL)
    list(GET _P 1 _DEST)
    list(GET _P 2 _LABEL)
    if(NOT EXISTS "${_DEST}")
        message(STATUS "Downloading ${_LABEL} (one-time — bundled into binary)…")
        file(DOWNLOAD "${_URL}" "${_DEST}" SHOW_PROGRESS STATUS _DL)
        list(GET _DL 0 _DL_CODE)
        if(NOT _DL_CODE EQUAL 0)
            message(FATAL_ERROR "Failed to download ${_LABEL}.")
        endif()
    endif()
endforeach()

set(HLJS_JS_H        "${CMAKE_CURRENT_BINARY_DIR}/hljs_js.h")
set(HLJS_CSS_LIGHT_H "${CMAKE_CURRENT_BINARY_DIR}/hljs_css_light.h")
set(HLJS_CSS_DARK_H  "${CMAKE_CURRENT_BINARY_DIR}/hljs_css_dark.h")

add_custom_command(OUTPUT "${HLJS_JS_H}"
    COMMAND ${XXD} -i -n hljs_js_data "${HLJS_JS}" > "${HLJS_JS_H}"
    DEPENDS "${HLJS_JS}" COMMENT "Embedding highlight.min.js" VERBATIM)
add_custom_command(OUTPUT "${HLJS_CSS_LIGHT_H}"
    COMMAND ${XXD} -i -n hljs_css_light_data "${HLJS_CSS_LIGHT}" > "${HLJS_CSS_LIGHT_H}"
    DEPENDS "${HLJS_CSS_LIGHT}" COMMENT "Embedding highlight-light.min.css" VERBATIM)
add_custom_command(OUTPUT "${HLJS_CSS_DARK_H}"
    COMMAND ${XXD} -i -n hljs_css_dark_data "${HLJS_CSS_DARK}" > "${HLJS_CSS_DARK_H}"
    DEPENDS "${HLJS_CSS_DARK}" COMMENT "Embedding highlight-dark.min.css" VERBATIM)

add_custom_target(gen_hljs_headers ALL
    DEPENDS "${HLJS_JS_H}" "${HLJS_CSS_LIGHT_H}" "${HLJS_CSS_DARK_H}")

# ── SQLite3 ───────────────────────────────────────────────────────────────────
if(APPLE)
    execute_process(COMMAND brew --prefix sqlite
        OUTPUT_VARIABLE _BREW_SQLITE
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_BREW_SQLITE AND EXISTS "${_BREW_SQLITE}/include/sqlite3.h")
        set(SQLite3_INCLUDE_DIRS "${_BREW_SQLITE}/include")
        set(SQLite3_LIBRARIES    "${_BREW_SQLITE}/lib/libsqlite3.dylib")
        message(STATUS "SQLite3: Homebrew at ${_BREW_SQLITE}")
    endif()
endif()
if(NOT SQLite3_LIBRARIES)
    find_package(SQLite3 REQUIRED)
endif()

# ── Sources ───────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/app_frame.cpp
    src/me_panel.cpp
    src/people_panel.cpp
    src/projects_panel.cpp
    src/chat_panel.cpp
    src/database.cpp
    src/context_builder.cpp
    src/llm.cpp
    src/llm_error.cpp
    src/llm_response.cpp
    src/markdown.cpp
    src/html_template.cpp
    src/logger.cpp
    src/inspector.mm
)

add_executable(advisor ${SOURCES})
add_dependencies(advisor gen_mermaid_header gen_hljs_headers)

target_include_directories(advisor PRIVATE src ${CMAKE_CURRENT_BINARY_DIR} ${SQLite3_INCLUDE_DIRS})
target_link_libraries(advisor PRIVATE ${wxWidgets_LIBRARIES} ${SQLite3_LIBRARIES})

if(APPLE)
    find_library(WEBKIT_FW WebKit)
    if(WEBKIT_FW)
        target_link_libraries(advisor PRIVATE ${WEBKIT_FW})
    endif()
endif()

install(TARGETS advisor DESTINATION bin)
