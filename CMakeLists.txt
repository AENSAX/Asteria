cmake_minimum_required(VERSION 3.21)

project(Asteria VERSION 0.1.6 LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Sql Multimedia Widgets Network)
qt_standard_project_setup(REQUIRES 6.5)

if(MSVC)
    add_compile_options(/utf-8)
endif()
include(cmake/OnnxRuntime.cmake)
# The source record is the single version pin for the bundled read-only dictionary.
set(tag_dictionary "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/ffdkj/tag.sqlite")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/ffdkj/SOURCE.json" tag_dictionary_record)
string(JSON tag_dictionary_hash GET "${tag_dictionary_record}" sha256)
string(JSON tag_dictionary_bytes GET "${tag_dictionary_record}" bytes)
file(SHA256 "${tag_dictionary}" tag_dictionary_actual_hash)
file(SIZE "${tag_dictionary}" tag_dictionary_actual_bytes)
if(NOT tag_dictionary_hash STREQUAL tag_dictionary_actual_hash OR NOT tag_dictionary_bytes EQUAL tag_dictionary_actual_bytes)
    message(FATAL_ERROR "Bundled tag dictionary does not match SOURCE.json")
endif()
add_library(asteria_ai STATIC src/taggertypes.h src/taggermodels.h src/taggermodels.cpp
    src/tagtranslation.h src/tagtranslation.cpp
    src/taggerfiles.h src/taggerfiles.cpp src/taggerengine.h src/taggerengine.cpp src/taggerworker.h src/taggerworker.cpp)
target_compile_features(asteria_ai PUBLIC cxx_std_20)
target_compile_definitions(asteria_ai PRIVATE
    ASTERIA_TAG_DICTIONARY_BYTES=${tag_dictionary_bytes}
    ASTERIA_TAG_DICTIONARY_SHA256="${tag_dictionary_hash}")
target_include_directories(asteria_ai PUBLIC src)
target_link_libraries(asteria_ai PUBLIC Qt6::Gui Qt6::Network Qt6::Sql asteria_ort dxgi)

add_library(asteria_core STATIC
    src/librarytypes.h src/importtypes.h
    src/taggertypes.h src/librarystore_tagger.cpp src/libraryworker_tagger.cpp
    src/importpreviewcache.h src/importpreviewcache.cpp
    src/imagedrop.h src/imagedrop.cpp src/imagedownload.h src/imagedownload.cpp src/libraryworker_import.cpp
    src/librarystore.h src/librarystore.cpp src/librarystore_metadata.cpp src/librarystore_storage.cpp src/librarystore_batch.cpp src/librarystore_artists.cpp src/librarystore_export.cpp src/librarystore_preferences.cpp src/librarystore_tags.cpp src/librarystore_transfer.cpp src/librarystore_order.cpp
    src/artisttypes.h src/artistmetadata.h src/artistmetadata.cpp src/artistmodel.h src/artistmodel.cpp
    src/collectionfilters.h src/collectionfilters.cpp src/collectionquery.h src/collectionquery.cpp
    src/libraryschema.h src/libraryschema.cpp src/sqlhelpers.h
    src/metadatatext.h src/metadatatext.cpp
    src/libraryworker.h src/libraryworker.cpp src/libraryworker_tags.cpp src/libraryworker_preferences.cpp src/libraryworker_transfer.cpp src/libraryworker_order.cpp
    src/mcpwork.h src/mcptools.h src/mcptools.cpp src/libraryworker_mcp.cpp
    src/windowpreferences.h src/windowpreferences.cpp src/mediatransfertypes.h
    src/filecopy.h src/filecopy.cpp src/dragfiles.h src/dragfiles.cpp
    src/tagtypes.h src/tagpagemodel.h src/tagpagemodel.cpp
    src/postselection.h src/postselection.cpp
    src/postmodel.h src/postmodel.cpp
    src/postpagemodel.h src/postpagemodel.cpp src/gridpreferences.h
)
target_compile_features(asteria_core PUBLIC cxx_std_20)
target_include_directories(asteria_core PUBLIC src)
target_link_libraries(asteria_core PUBLIC Qt6::Gui Qt6::Sql Qt6::Network)

qt_add_executable(Asteria WIN32
    src/main.cpp
)

qt_add_resources(Asteria application_assets
    PREFIX "/"
    FILES resources/icons/app.ico
)
if(WIN32)
    configure_file(resources/windows.rc.in "${CMAKE_CURRENT_BINARY_DIR}/asteria_icon.rc" @ONLY)
    target_sources(Asteria PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/asteria_icon.rc")
endif()

set(asteria_qml_files
    qml/AiSettingsPage.qml
    qml/Main.qml
    qml/SecondaryMenuBar.qml
    qml/UiChoiceMenu.qml
    qml/UiCheckBox.qml
    qml/ImportPage.qml
    qml/ImportTile.qml
    qml/ImportStatusText.qml
    qml/Theme.qml
    qml/SettingsPage.qml
    qml/ColorSettingRow.qml
    qml/NamespaceColorSettings.qml
    qml/ColorSettings.qml
    qml/FontSettings.qml
    qml/TagCompletion.qml
    qml/TagButton.qml
    qml/TagLink.qml
    qml/TagOverview.qml
    qml/TagSearchField.qml
    qml/PostFilterMenu.qml
    qml/StorageSettingsPage.qml
    qml/TrashBadge.qml
    qml/PostGrid.qml
    qml/PostContextMenu.qml
    qml/GridSettings.qml
    qml/ColorPicker.qml
    qml/UiText.qml
    qml/UiScrollBehavior.qml
    qml/UiScrollView.qml
    qml/UiSectionTitle.qml
    qml/UiTextField.qml
    qml/UiTextArea.qml
    qml/UiInputSurface.qml
    qml/UiMenuButton.qml
    qml/UiButton.qml
    qml/UiFeedback.qml
    qml/ModalWindow.qml
    qml/NotificationCenter.qml
    qml/NotificationCard.qml
    qml/TagsPage.qml
    qml/TagRenameEditor.qml
    qml/ArtistsPage.qml
    qml/ArtistDetails.qml
    qml/ArtistEditor.qml
    qml/PostsPage.qml
    qml/PostSidebar.qml
    qml/PostEditor.qml
    qml/PostOrderDrag.qml
    qml/PostThumbnail.qml
    qml/PostQueue.qml
    qml/MediaViewer.qml
    qml/PostMediaView.qml
    qml/VideoViewer.qml
    qml/TitleBar.qml
    qml/NavigationLink.qml
    qml/CaptionButton.qml
    qml/WindowResizeArea.qml
)

foreach(qml_file IN LISTS asteria_qml_files)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(Asteria
    URI Asteria
    VERSION 1.0
    DEPENDENCIES QtQml.Models
    QML_FILES ${asteria_qml_files}
    SOURCES
        src/taggercontroller.h src/taggercontroller.cpp src/librarycontroller_tagger.cpp
        src/importworkspace.h src/importworkspace.cpp src/importscanner.h src/importscanner.cpp
        src/localmcpserver.h src/localmcpserver.cpp src/librarycontroller_mcp.cpp
        src/traycontroller.h src/traycontroller.cpp
        src/appearancesettings.h src/appearancesettings.cpp
        src/windowstate.h src/windowstate.cpp
        src/windowactions.h
        src/windowactions.cpp
        src/librarycontroller.h
        src/librarycontroller.cpp src/librarycontroller_collection.cpp src/librarycontroller_tasks.cpp src/librarycontroller_transfer.cpp src/librarycontroller_order.cpp src/librarycontroller_selection.cpp src/librarycontroller_edit.cpp src/librarycontroller_tags.cpp src/librarycontroller_filters.cpp src/artistcontroller.h src/artistcontroller.cpp src/tagcontroller.h src/tagcontroller.cpp
)

target_compile_features(Asteria PRIVATE cxx_std_20)
target_include_directories(Asteria PRIVATE src)
target_link_libraries(Asteria PRIVATE asteria_core asteria_ai Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Widgets delayimp)
target_link_options(Asteria PRIVATE /DELAYLOAD:onnxruntime.dll)
foreach(ai_dll IN LISTS ASTERIA_AI_DLLS)
    add_custom_command(TARGET Asteria POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ai_dll}" "$<TARGET_FILE_DIR:Asteria>")
endforeach()
add_custom_command(TARGET Asteria POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Asteria>/data/ffdkj"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/ffdkj/tag.sqlite"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/ffdkj/LICENSE.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/ffdkj/SOURCE.json"
        "$<TARGET_FILE_DIR:Asteria>/data/ffdkj"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Asteria>/licenses/ai"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ort_root}/LICENSE" "$<TARGET_FILE_DIR:Asteria>/licenses/ai/ONNX-Runtime-LICENSE.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ort_root}/ThirdPartyNotices.txt" "$<TARGET_FILE_DIR:Asteria>/licenses/ai/ONNX-Runtime-ThirdPartyNotices.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dml_root}/LICENSE.txt" "$<TARGET_FILE_DIR:Asteria>/licenses/ai/DirectML-LICENSE.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dml_root}/ThirdPartyNotices.txt" "$<TARGET_FILE_DIR:Asteria>/licenses/ai/DirectML-ThirdPartyNotices.txt")
target_compile_definitions(Asteria PRIVATE ASTERIA_VERSION="${PROJECT_VERSION}")

qt_add_executable(AsteriaMcp src/mcp_main.cpp src/mcpendpoint.h)
target_compile_features(AsteriaMcp PRIVATE cxx_std_20)
target_link_libraries(AsteriaMcp PRIVATE Qt6::Core Qt6::Network)
target_compile_definitions(AsteriaMcp PRIVATE ASTERIA_VERSION="${PROJECT_VERSION}")
