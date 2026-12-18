        AREA    THEKING_AUDIO_STUB, DATA, READONLY
        ; 真实音频现由SimpleFOC.c直接包含，保留空文件用于兼容已经打开的Keil工程缓存
        END                             ; 空兼容文件不再导出符号或重复占用40KB Flash
