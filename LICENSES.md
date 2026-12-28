# Licenças de terceiros — DK Secret Link 愛

O DK Secret Link é distribuído com componentes de código aberto.
Pra compartilhar/vender o plugin, mantenha este arquivo junto.

## yt-dlp (motor de download)
- Fonte oficial: https://github.com/yt-dlp/yt-dlp/releases
  (Windows: `yt-dlp.exe`; macOS: `yt-dlp_macos`, universal2)
- Licença: **The Unlicense** (domínio público). Livre pra uso comercial
  e redistribuição. O binário se auto-atualiza (`yt-dlp -U`).

## FFmpeg (só na versão Windows)
- Fonte: builds estáticos do gyan.dev (https://www.gyan.dev/ffmpeg/builds/),
  ligados a partir da página oficial do FFmpeg.
- Licença: **GPL v3** (build "essentials" do gyan.dev inclui componentes
  GPL). Redistribuir o binário exige disponibilizar o código-fonte
  correspondente do FFmpeg — ele está em https://ffmpeg.org/download.html
  e nas fontes do gyan.dev. O DK Secret Link apenas executa o FFmpeg
  como programa separado; o código do plugin não é derivado dele.
- **No macOS o FFmpeg não é incluído**: a conversão usa o `afconvert`,
  ferramenta do próprio macOS. Isso evita a questão GPL no Mac e o
  problema de builds Intel-only rodando via Rosetta.

## DPF / DGL / pugl (framework do plugin)
- Fonte: https://github.com/DISTRHO/DPF (pasta `vendor/DPF`)
- Licença: **ISC** (ver `vendor/DPF/LICENSE`). Pugl: ISC. NanoVG: zlib.
  Fonte DejaVu embutida: licença livre da DejaVu (Bitstream Vera).

## VST3
- VST é marca da Steinberg Media Technologies GmbH. O formato VST3 é
  usado via DPF; distribuir o plugin não exige licença paga da Steinberg
  para o formato em si, mas não use o logo oficial do VST sem acordo.

## Conteúdo baixado
- O plugin baixa apenas links públicos do YouTube, sem login, sem
  contornar proteção. Use com conteúdo próprio ou com direitos de uso.
  A responsabilidade pelo uso é de quem baixa.
