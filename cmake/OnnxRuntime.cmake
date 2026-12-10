# Fixed native SDKs; download only during configure, never execute package scripts.
set(ASTERIA_AI_SDK_DIR "${CMAKE_BINARY_DIR}/_deps/ai" CACHE PATH "ONNX Runtime SDK cache")
function(asteria_nuget name version hash out)
    set(folder "${ASTERIA_AI_SDK_DIR}/${name}-${version}")
    if(NOT EXISTS "${folder}/.complete")
        file(MAKE_DIRECTORY "${folder}")
        set(archive "${ASTERIA_AI_SDK_DIR}/${name}-${version}.zip")
        file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/${name}/${version}/${name}.${version}.nupkg"
            "${archive}" EXPECTED_HASH "SHA256=${hash}" TLS_VERIFY ON TIMEOUT 180 INACTIVITY_TIMEOUT 30 STATUS result)
        list(GET result 0 status)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "Cannot obtain ${name}: ${result}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${folder}")
        file(WRITE "${folder}/.complete" "${hash}")
    endif()
    set(${out} "${folder}" PARENT_SCOPE)
endfunction()
asteria_nuget(microsoft.ml.onnxruntime.directml 1.24.4 57e9f11b73437bef7a309496135d4c1f96b1a8e9ddba60013fa27bfc1d788681 ort_root)
asteria_nuget(microsoft.ai.directml 1.15.4 4e7cb7ddce8cf837a7a75dc029209b520ca0101470fcdf275c1f49736a3615b9 dml_root)
add_library(asteria_ort SHARED IMPORTED)
set_target_properties(asteria_ort PROPERTIES
    IMPORTED_IMPLIB "${ort_root}/runtimes/win-x64/native/onnxruntime.lib"
    IMPORTED_LOCATION "${ort_root}/runtimes/win-x64/native/onnxruntime.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${ort_root}/build/native/include;${dml_root}/include")
set(ASTERIA_AI_DLLS "${ort_root}/runtimes/win-x64/native/onnxruntime.dll"
    "${ort_root}/runtimes/win-x64/native/onnxruntime_providers_shared.dll" "${dml_root}/bin/x64-win/DirectML.dll")
