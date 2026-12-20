# Changelog — Encore M3Pro

## [1.1.2-alpha.1] - 2026-12-20

Primeira release funcional instalada permanentemente na NAND (`mtd3`) via recovery oficial, baseada na FW 1.1.1 oficial do FiiO M3 Pro.

### Adicionado
- **`78` Botão nativo `Shuffle All` na barra de título** (`RelativeLayout` `340×66 px`, ícone oficial `35×35` `btn_playview_meuns_random_{n,p}.png`, margem direita `14 px`, `unload_bmp` automático).
- **`79` Pipeline de empacotamento e assinatura OTA** com verificação 75/75 contra o `res/key/key.pub` real do `mtd2` e diff canônico `1/2.135` entradas no rootfs.
- Suítes automatizadas de teste em `qemu-mipsel` (`58M`, `70`, `78`) e host `libsqlite3` (ASan/UBSan).

### Melhorado
- **`58M` Cache de títulos SQLite (Strategy D):** varredura única `SELECT ID, TITLE, NAME FROM SONG` + heapsort + busca binária + pool contíguo com `realloc` *shrink-to-fit*.
- **`70` Shuffle Fisher-Yates in-place `O(N)`** substituindo a implementação `O(N²)` original em `generate_random_idx`.

### Corrigido
- Invalidação de cache no hook `db_song_data_set_remove` (`0x005c02f4`) e limpeza em duplo carregamento.
- Prevenção de aliasing/UAF no buffer compartilhado `*(toolbar + 0xd8)` de `get_toolbar_random_mode_{n,p}`.
- Geração de índice aleatório com `sqlite3_randomness` + divisão `divu` *unsigned* (sem `srand`, sem índice negativo).

### Segurança
- `mtd0` (`uboot`), `mtd1` (`kernel`), `mtd2` (`recovery`) e `mtd4` (`data`) permanecem bit-a-bit inalterados (`update000..005.zip` originais).
