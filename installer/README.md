# DK Secret Link 愛 — instalador Windows

`DKSecretLink-Setup.exe`: instalador único (GUI, PT-BR, pede administrador via
UAC) que embute 4 payloads como recursos RCDATA e instala:

| Payload | Destino |
|---|---|
| `DKSecretLink.vst3` | `C:\Program Files\Common Files\VST3\DKSecretLink.vst3` |
| `dksecretlink-engine.exe` | `%LOCALAPPDATA%\DKSecretLink\` |
| `yt-dlp.exe` | `%LOCALAPPDATA%\DKSecretLink\` |
| `ffmpeg.exe` | `%LOCALAPPDATA%\DKSecretLink\` (+ `version.txt`) |

Sobrescreve arquivos existentes (upgrade). Se um arquivo estiver travado
(ex.: FL Studio aberto com o plugin), mostra erro em PT-BR com Repetir/Cancelar.
Sem escrita no registro e sem desinstalador: pra remover, apagar o `.vst3` da
pasta VST3 e a pasta `%LOCALAPPDATA%\DKSecretLink`.

## Build (Linux, mingw-w64)

```sh
./build.sh                    # release: exige os 4 payloads reais, falha alto se faltar
./build.sh --placeholder-test # teste: placeholder PE marcado p/ plugin/engine ausentes;
                              # o .exe gerado avisa e NÃO instala nada
```

Payloads próprios são lidos em tempo de build de
`../bin/DKSecretLink.vst3/Contents/x86_64-win/DKSecretLink.vst3` e
`../engine/build/dksecretlink-engine.exe` (sobrescrevíveis via `$VST3_PATH` /
`$ENGINE_PATH`). yt-dlp/ffmpeg ficam em `payload/` — fontes, versões, hashes e
licenças em `payload/SOURCES.md`.

Arquivos: `installer.cpp` (instalador), `installer.manifest`
(`requireAdministrator`), `build.sh`, `payload/`, `build/` (gerados; inclui
`installer-link-check.exe`, só validação de link do código release — não distribuir).

## Avisos

- **Não assinado:** o Windows SmartScreen vai mostrar "O Windows protegeu o
  computador" na primeira execução (Mais informações → Executar assim mesmo).
  Assinatura de código resolveria; fora do escopo por enquanto.
- **Tamanho ~131 MiB**, dominado pelo `ffmpeg.exe` estático (105,5 MiB) +
  `yt-dlp.exe` (22,6 MiB), embutidos sem compressão.
- Não testado em Windows real a partir do ambiente de build (sem Windows/Wine);
  verificado por inspeção do PE (manifesto, recursos, imports).
