# slot_hash_scan — статическое разрешение слотов Nuar по хешу кода

Дескриптор слота Nuar (0xE8 байт, напр. `off_2A30700`) хранит в `+0x58` не хеш имени, а **FNV-1a 64 по 16 замаскированным
инструкциям начала функции в libunity.so** (`sub_270F240`): `+0x60` u16 = число инструкций, `+0x64/+0x68` = ожидаемые 1-я/2-я
инструкции (0 = не проверять), `+0x90..` = второй хеш для хвостового `B`. Маски: B/BL → опкод, ADR/ADRP → опкод+Rd,
B.cond, TBZ/TBNZ, CBZ/CBNZ, LDR literal, ADD/SUB imm и LDUR-группа → без immediate. Константа `qword_3361528 = 0x6902bc58b93527c9`.

Использование: `scan <text.bin> <base_hex> <desc.txt>`, где `text.bin` — исполняемый PT_LOAD libunity.so (файл по смещению),
`desc.txt` — строки `desc_va hash len w0 w1` (hex, hex, dec, hex, hex). Результат — RVA кандидатов.
Проверено на libunity_check/lib/arm64-v8a/libunity.so (sha256 9a2aaea4…59c7), PT_LOAD #2 (base 0x5896080).
