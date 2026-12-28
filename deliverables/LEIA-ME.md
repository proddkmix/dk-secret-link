# DK Secret Link 愛

Plugin pro FL Studio: cola o link do YouTube, ele baixa o áudio em WAV,
detecta o BPM e o tom, e você arrasta o arquivo direto pra playlist.

A tela é só a logo 愛 pequenininha no meio do preto e a barrinha do link
embaixo. Nada além disso (e os textinhos discretos "DK Secret" e
"Versão 1.0" nos cantos de baixo).

## Instalação

1. Dá dois cliques no **DKSecretLink-Setup.exe**.
2. Se aparecer a tela azul do Windows (SmartScreen), clica em
   **Mais informações** e depois em **Executar assim mesmo**.
   Isso acontece porque o instalador não tem assinatura paga de empresa —
   é normal pra plugin independente.
3. O Windows pede permissão de **administrador**: clica em **Sim**.
   O instalador coloca o plugin na pasta padrão de VST3 e o motor dele
   na sua pasta de usuário. Não precisa copiar nada na mão.
4. Abre o FL Studio: **Options → Manage plugins → Find installed plugins**
   e espera o scan terminar. Dica: desliga o **"Rescan plugins with errors"**
   pra ele não reescanear tudo — o scan fica rápido.
5. Marca a estrela do **DK Secret Link** na lista, fecha o Plugin Manager
   e adiciona ele no Channel Rack pelo **+**, igual qualquer instrumento.

## Como usar

1. Copia o link do vídeo no YouTube.
2. Clica na barrinha embaixo da logo, cola com **Ctrl+V** e aperta **Enter**.
   (Botão direito na barrinha também cola o link. Se a barra estiver vazia
   e o link já estiver copiado, só apertar **Enter** cola e baixa.)
3. A linhazinha vermelha mostra o progresso. Quando terminar, a barra
   mostra o nome do arquivo.
4. **Arrasta a área preta** (a logo ou qualquer ponto acima da barrinha)
   pra playlist ou pro Channel Rack do FL — o WAV vai junto.
   Um clique simples ali (sem arrastar) abre a pasta com o arquivo selecionado.
   Pra baixar outro, clica na barrinha (ela limpa) e cola o próximo link.
   **Esc** limpa a barra; com a barra já vazia, o Esc devolve as teclas pro FL.

## Se não conseguir escrever na barra

A versão 1.0 tinha esse problema no FL: as teclas não chegavam no plugin.
Na 1.0.1 a barrinha é um campo de texto de verdade do Windows, então
digitar e colar funcionam. Se ainda assim não escrever:

1. **Clica dentro da barrinha primeiro** — a borda fica vermelha quando
   ela está com o foco — e tenta **Ctrl+V** ou digitar.
2. Tenta o **botão direito** na barrinha: ele cola o link copiado.
3. Fecha e reabre a janela do plugin no FL (ele já abre com a barra focada).
4. Confere se você instalou a versão nova por cima da antiga (abaixo).

## Atualizar (instalar por cima)

Fecha o FL Studio primeiro (senão o Windows pode travar o arquivo do
plugin em uso), roda o **DKSecretLink-Setup.exe** novo do mesmo jeito da
instalação e abre o FL de novo. Não precisa desinstalar nada antes.

Os arquivos ficam salvos em `Downloads\DK Secret Link`, com o kanji na frente
do nome, assim:

```
愛 nome da track - 140BPM - Fmin.wav
```

## BPM e tom

O plugin analisa o áudio baixado e detecta BPM e tom sozinho. Se o título
do vídeo já disser o BPM ou o tom, ele usa o do título. É uma sugestão
bem calibrada pra trap (ele já entende a pegadinha do 70 vs 140), mas
confere de ouvido: em material ambíguo o tom pode cair no relativo.

## Velocidade

A 1.0.2 foi otimizada pra baixar o mais rápido possível: o motor pede o
título e o áudio numa chamada só (antes eram duas, e cada uma pagava a
busca no YouTube), baixa com fragmentos em paralelo, e a análise de
BPM/tom roda numa janela curta da track em vez do arquivo inteiro.
No teste com um beat de ~2 minutos, o total caiu de ~13,4s pra ~9,4s.
O teto continua sendo o YouTube: se ele limitar a velocidade ou devolver
erro 403, o motor tenta de novo uma vez com links novos.

## Atualização automática

O plugin é dividido em duas partes: a casquinha VST3 dentro do FL (a tela)
e um motor na sua pasta de usuário (`%LOCALAPPDATA%\DKSecretLink`) que baixa,
converte e analisa. A parte que quebra quando o YouTube muda é o motor —
e ele se atualiza sozinho, sem pedir administrador, quando o plugin fica
ocioso depois de abrir (uma vez por dia, com volta pra versão anterior se
algo falhar — e nunca no meio de um download).

## Limites (de propósito)

- Só links **públicos do YouTube**. Vídeo privado, com restrição de idade
  ou que pede login vai dar erro — o plugin não usa cookies nem login.
- Nada de Spotify/streaming: o áudio dessas plataformas é protegido.
- Usa pra baixar **conteúdo seu ou que você tem direito de usar**
  (seu próprio vídeo, sample liberado, referência sua).

## Desinstalar

Apaga `C:\Program Files\Common Files\VST3\DKSecretLink.vst3` e a pasta
`%LOCALAPPDATA%\DKSecretLink`. Os WAVs baixados ficam em
`Downloads\DK Secret Link` — apaga se quiser.

## Pra compilar de novo

`./build.sh` na raiz do projeto (precisa do mingw-w64 no Linux).
Ele monta o motor, a casca VST3 e o instalador, e gera os entregáveis
em `deliverables/`. Os binários de terceiros (yt-dlp, ffmpeg) ficam em
`installer/payload/` com fontes e licenças em `installer/payload/SOURCES.md`.
