# Encore M3Pro

Firmware customizado, patches cirúrgicos de performance, melhorias de UX/UI, auditorias e ferramentas OTA reproduzíveis para dar uma nova vida ao **FiiO M3 Pro** (base FW 1.1.1 — Ingenic X1000E, MIPS32r2/O32, Linux 3.10.14, MiniGUI 3.2, 56 MB RAM).

> **Aviso legal:** este repositório **não** distribui binários proprietários da FiiO nem pacotes `M3Pro.zip`. Você deve fornecer o seu próprio `M3Pro.zip` oficial da FW 1.1.1 (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`). Modificações de firmware são por conta e risco do usuário — mantenha sempre o `M3Pro.zip` original pronto para rollback oficial (`Vol+ + Power`).

---

## O que a `v1.1.2-alpha.1` entrega

Apenas **2.146 bytes** alterados no binário `/usr/project/bin/player` (de `8.140.506` bytes), sem tocar em `uboot` (`mtd0`), `kernel` (`mtd1`), `recovery` (`mtd2`) ou dados do usuário (`mtd4`):

1. **Cache de títulos SQLite em varredura única (`58M`)** — `patches/58m_title_cache/`
   - Substitui consultas por item por uma única varredura `SELECT ID, TITLE, NAME FROM SONG` + heapsort + busca binária + pool contíguo com `realloc` *shrink-to-fit*.
   - Corrige invalidação no hook `remove` (`0x005c02f4`) e limpeza em duplo carregamento.
   - ~26,5× mais rápido no host sobre `song_real.db` (`2.744` faixas, `53,7 KB` de RAM; ~`391 KB` projetados para `20.000` faixas).
2. **Shuffle Fisher-Yates in-place `O(N)` (`70`)** — `patches/70_shuffle_oN/`
   - Reescreve `generate_random_idx` (`0x00463e4c..0x00463fec`) eliminando o deslocamento `O(N²)` original.
   - ~147× mais rápido no QEMU (`N=4.000`, `1×16 KB` vs `2×16 KB`).
3. **Botão nativo `Shuffle All` na barra de título (`78`)** — `patches/78_shuffle_all_btn/`
   - Integração limpa via `create_title_container_win_ex` (`0x0068c360`) com ícone oficial `35×35` (`/topbar/btn_playview_meuns_random_{n,p}.png`), margem direita `14 px` e `unload_bmp` automático.
   - Evita o bug de aliasing de `*(toolbar + 0xd8)` aplicando `_p` via `image_view_set_press_path`.
   - Usa `sqlite3_randomness` + `divu` *unsigned* e `window_block_msg` contra duplo-toque.
   - Funciona em **All Songs** e em sub-listas (**Álbum / Artista / Gênero / Playlist**).

---

## Status de validação (`v1.1.2-alpha.1`)

- **Off-device:**
  - Auditoria byte-a-byte: `0` bytes não autorizados, `0` sobreposição entre `58M`, `70` e `78`, `PT_LOAD` e `DYNAMIC` idênticos.
  - `qemu-mipsel`: `58M` (`21/21`, `0 leaks`), `70` (`O(N)`), `78` (`12/12`).
  - Host `libsqlite3` + ASan/UBSan: `67-58M-REAL-SQLITE-ASAN-ALL-OK`.
  - UBIFS: `70.090.752 B` (`552,0` LEBs, diff `+0 B`), manifesto canônico com exatamente **`1 / 2.135`** entrada alterada (`usr/project/bin/player`, `0775`, `1010:1010`).
  - Assinatura OTA: **75/75** `update*.zip` verificados (`openssl cms -verify -binary` + PKCS#1 v1.5 RSA-2048 contra `res/key/key.pub` real do `mtd2`).
- **Hardware real (FiiO M3 Pro):**
  - Testado via `mount --bind` (Rodadas 76 e 78) e **instalado permanentemente na NAND (`mtd3`) via recovery oficial**.
  - Confirmado: boot limpo, lista mais leve, shuffle rápido, botão `Shuffle All` alinhado e funcional, **USB DAC** OK.
- **Pendente para Beta / Estável:**
  - Teste ao vivo do hook `remove` (adicionar + apagar 1 faixa descartável).
  - Teste em sub-listas, títulos longos e biblioteca grande (5k–20k faixas).
  - Uso contínuo (sleep/wake, bateria, busca A–Z).

---

## Estrutura do repositório

```text
patches/
  58m_title_cache/       # Helper C MIPS32 + linker script + patcher Python + hashes
  70_shuffle_oN/         # Fisher-Yates O(N) em C MIPS32 + linker script
  78_shuffle_all_btn/    # Botão Shuffle All em MIPS32 asm + linker script + patcher + hashes
tools/
  72_signapk_wholefile.py            # Verificador/assinador SignApk whole-file (footer 0xFFFF)
  79_build_and_sign_ota.py           # Empacotador OTA + verificação 75/75 contra mtd2 key.pub
  67_gerar_songdb_sintetico_de_pasta.py
tests/
  58m_qemu/              # Suíte QEMU (21 cenários)
  58m_sqlite/            # Suíte host libsqlite3 + ASan/UBSan
  70_shuffle_qemu/       # Benchmark/validação QEMU Fisher-Yates O(N)
  78_shuffle_btn_qemu/   # Suíte QEMU botão Shuffle All (12 cenários)
docs/                    # Relatórios técnicos das Rodadas 65–80
```

---

## Referência de hashes (`v1.1.2-alpha.1`)

| Artefato | SHA-256 |
| --- | --- |
| `M3Pro.zip` original (FW 1.1.1) | `fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932` |
| `player` original (FW 1.1.1) | `56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621` |
| `player` patcheado (`58M+70+78`) | `eb7f80cadecfde0d6b816dbfee1c368b34b202e11ea2dc2734c04eb2428dc102` |
| `system.ubi` mínimo (`58M+70+78`) | `605e6301e6f5d3c4ef4fa05ff94e85e037e91d60892897b396aa72afa832ab7e` |
| OTA assinado (`79_M3Pro_mod_58m_70_78.zip`) | `839bc9c0769aff4355d821d0733d930c6f0504bea34d97efaf32d39f2d312480` |

> **Nota sobre caminhos nos scripts:** alguns scripts Python (`66_`, `78_`, `79_`) usam o diretório de trabalho local da sessão de desenvolvimento (`/home/antigravity/FiiO-M3Pro`). Ajuste a constante `BASE` se rodar em outro caminho.

---

## Segurança e rollback

- **NUNCA** execute `/etc/init.d/S90adb` no M3 Pro (esse script contém `ubiformat /dev/mtd4 -y`).
- **Rollback oficial:** copie o `M3Pro.zip` original (`fb030a84…`) para a raiz do microSD, desligue o aparelho e ligue segurando **`Vol+` + `Power`**.
- Veja [docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt](docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt) para detalhes do modo ADB nativo (`M3Pro20200418.bin`) e da `testkey` pública do SDK Ingenic X1000.

## Roadmap (além do Shuffle)

A `v1.1.2-alpha.1` é só o primeiro passo do **Encore M3Pro**:
- **Estabilidade & validação de escala:** teste ao vivo do hook `remove`, sub-listas, títulos longos e bibliotecas de 10k–20k faixas.
- **Identidade & polimento de UI:** exibir versão `Encore 1.1.2` em *About*, truncamento/espaçamento de títulos longos, ajustes visuais e temas.
- **Novas funções & UX:** melhorias de navegação, reprodução e fluxo diário pensadas para tirar mais do hardware X1000E sem comprometer bateria nem estabilidade.

## Licença

Código original dos patches, ferramentas, testes e documentação sob licença [MIT](LICENSE). Firmwares, imagens e marcas da FiiO / Ingenic pertencem aos respectivos proprietários.
