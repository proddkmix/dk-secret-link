# DK Secret Link 愛 — instalação no MacBook

Plugin pro FL Studio: você cola o link do YouTube, ele baixa o áudio em
WAV já com o BPM e o tom no nome do arquivo, e você arrasta direto pra
playlist. Funciona em MacBook Apple Silicon (M1, M2, M3...) e Intel.

## Instalar (2 minutos, sem terminal)

1. Baixe e abra o **DKSecretLink-mac.zip** e dê dois cliques no
   **DKSecretLink-mac.pkg**.
2. **Se o Mac bloquear** dizendo que não pode verificar o desenvolvedor
   (acontece porque é um plugin independente, sem assinatura paga da
   Apple): feche o aviso, clique no arquivo **com o botão direito**
   (ou segure **Control** e clique) e escolha **Abrir**. Na janelinha
   que aparece, clique em **Abrir** de novo.
   - Se mesmo assim não abrir: vá em **Ajustes do Sistema →
     Privacidade e Segurança**, role até o fim e clique em
     **Abrir Mesmo Assim** ao lado do aviso do DKSecretLink-mac.pkg.
     Depois dê dois cliques no instalador outra vez.
3. No instalador, clique em **Continuar** e depois em **Instalar**.
   Ele **não pede senha** e não mexe em nada do sistema: instala só na
   sua pasta de usuário.
4. Abra o **FL Studio**: **Options → Manage plugins → Find installed
   plugins** e espere o scan terminar.
5. Marque a estrela do **DK Secret Link** na lista, feche o Plugin
   Manager e adicione ele no Channel Rack pelo **+**, igual qualquer
   instrumento.

## Como usar

1. Copie o link do vídeo no YouTube (**Command+C**).
2. Clique na barrinha embaixo da logo 愛, cole com **Command+V**
   (no Mac é Command, não Control) e aperte **Enter**.
   Botão direito na barrinha também cola o link.
3. A linhazinha vermelha mostra o progresso. Quando terminar, a barra
   mostra o nome do arquivo.
4. **Arraste a área preta** (a logo ou qualquer ponto acima da
   barrinha) pra playlist do FL — o WAV vai junto. Um clique simples
   ali abre o Finder com o arquivo selecionado.
5. Pra baixar outro, clique na barrinha (ela limpa) e cole o próximo
   link. **Esc** limpa a barra; com a barra já vazia, o Esc devolve
   as teclas pro FL.

Os arquivos ficam em **Downloads → DK Secret Link**, com o kanji na
frente do nome, assim: `愛 nome da track - 140BPM - Fmin.wav`.

## Se não conseguir colar/escrever na barra

1. **Clique dentro da barrinha primeiro** — a borda fica vermelha
   quando ela está com o foco — e tente **Command+V** ou digitar.
2. Tente o **botão direito** (ou Control+clique) na barrinha: ele cola
   o link copiado.
3. Feche e reabra a janela do plugin no FL (ele já abre com a barra
   focada, pronto pra colar).

## Atualizar

Feche o FL Studio, rode o **DKSecretLink-mac.pkg** novo do mesmo jeito
e abra o FL de novo. Não precisa desinstalar nada antes. O motor de
download também se atualiza sozinho de vez em quando, sem você fazer
nada.

## Desinstalar

Apague estas duas coisas no Finder:
- `~/Library/Audio/Plug-Ins/VST3/DKSecretLink.vst3`
  (no Finder: menu **Ir → Ir para a Pasta…** e cole o caminho)
- a pasta `~/Library/Application Support/DKSecretLink`

Use só com vídeos seus ou que você tem direito de usar.
