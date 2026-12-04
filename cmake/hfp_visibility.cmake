# Compile-time plane visibility.
#
# Each library compiles against a generated include view that contains
# symlinks only to the plane roots it may see. A forbidden include then fails
# in the compiler with "No such file or directory"; no regex scan is involved.
#
# Views:
#   domains    -> domains/
#   components -> domains/ components/
#   infra      -> infra/
#   target     -> domains/ components/ infra/ targets/<line>/<target>/
function(hfp_include_view name)
  set(view "${CMAKE_BINARY_DIR}/include-views/${name}")
  file(REMOVE_RECURSE "${view}")
  file(MAKE_DIRECTORY "${view}")
  foreach(relative ${ARGN})
    get_filename_component(parent "${view}/${relative}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    if(NOT IS_DIRECTORY "${HFP_ROOT}/${relative}")
      message(FATAL_ERROR "visibility root missing: ${relative}")
    endif()
    file(CREATE_LINK "${HFP_ROOT}/${relative}" "${view}/${relative}" SYMBOLIC)
  endforeach()
  set(HFP_VIEW_${name} "${view}" PARENT_SCOPE)
endfunction()

function(hfp_object_library name)
  cmake_parse_arguments(ARG "" "" "VIEW;SOURCES" ${ARGN})
  if(NOT ARG_SOURCES)
    # A plane with no selected source contributes nothing to the link. The
    # target recipe still names the plane; the build simply has no objects.
    return()
  endif()
  add_library(${name} OBJECT ${ARG_SOURCES})
  hfp_include_view(${name} ${ARG_VIEW})
  set(view "${HFP_VIEW_${name}}")
  target_include_directories(${name} PRIVATE "${view}")
  # Debug paths must name the real repository file, not the view symlink, so
  # the linker map and DWARF attribute symbols to the owning source.
  target_compile_options(${name} PRIVATE
      "-ffile-prefix-map=${view}=${HFP_ROOT}")
  set(HFP_LIB_${name} ${name} PARENT_SCOPE)
  set(HFP_VIEW_${name} "${view}" PARENT_SCOPE)
endfunction()
