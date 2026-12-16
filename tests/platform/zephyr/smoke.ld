/* Fixed smoke status slot shared by every platform-matrix image. */
SECTION_PROLOGUE(.smoke, 0x2000FF00 (NOLOAD),)
{
    KEEP(*(.smoke))
} GROUP_LINK_IN(RAM)
