set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv)

# One RV32 toolchain for every Renergy product. RISCV_TOOLCHAIN_DIR may point
# at a package root; otherwise the system riscv64-unknown-elf tools are used.
if(DEFINED ENV{RISCV_TOOLCHAIN_DIR}
   AND EXISTS "$ENV{RISCV_TOOLCHAIN_DIR}/bin/riscv64-unknown-elf-gcc")
    set(_rv "$ENV{RISCV_TOOLCHAIN_DIR}/bin/riscv64-unknown-elf-")
else()
    set(_rv "riscv64-unknown-elf-")
endif()

set(CMAKE_C_COMPILER "${_rv}gcc")
set(CMAKE_ASM_COMPILER "${_rv}gcc")
set(CMAKE_OBJCOPY "${_rv}objcopy")
set(CMAKE_OBJDUMP "${_rv}objdump")
set(CMAKE_NM "${_rv}nm")
set(CMAKE_AR "${_rv}ar")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
# RV32IMA plus the C extension: the low end of both Nuclei N200/N300 cores.
# medany addresses both 0x0 and 0x80000000; relaxation is off so `la` never
# depends on a data-relative gp offset.
set(CMAKE_C_FLAGS_INIT "-march=rv32imac -mabi=ilp32 -mcmodel=medany -mno-relax -msmall-data-limit=0")
set(CMAKE_ASM_FLAGS_INIT "-march=rv32imac -mabi=ilp32 -mcmodel=medany -mno-relax")
