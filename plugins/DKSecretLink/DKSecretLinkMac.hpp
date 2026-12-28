// DK Secret Link 愛 - camada macOS (declaracoes puras em C++).
//
// Por que existe: igual ao Windows, a barrinha desenhada no NanoVG nao
// recebe teclas dentro do FL Studio (o host fica com o foco). No Mac a
// solucao e um NSTextField nativo de verdade, filho da NSView do DPF/pugl:
// clica na barra, o campo vira first responder, Cmd+V cola, Enter baixa.
//
// Este header NAO inclui Cocoa: handles sao void* (NSView*/objeto opaco)
// pra DKSecretLinkUI.cpp continuar C++ comum. A implementacao ObjC++
// esta em DKSecretLinkMac.mm e so entra no build do macOS (Makefile).
#ifndef DK_SECRET_LINK_MAC_HPP_INCLUDED
#define DK_SECRET_LINK_MAC_HPP_INCLUDED

#include <string>
#include <vector>

namespace DKMac {

// Callbacks do campo de texto nativo de volta pra UI (C++).
// Todos sao chamados na thread principal (eventos do AppKit).
// context e o ponteiro da UI; quem cria o campo garante que a UI vive
// mais que o campo (o destrutor da UI chama destroyTextField).
struct TextFieldCallbacks {
    void* context;
    void (*onTextChanged)(void* context);     // digitou/colou/apagou
    void (*onEnter)(void* context);           // Enter na barra
    void (*onEscape)(void* context);          // Esc na barra
    void (*onRightClickPaste)(void* context); // botao direito / Ctrl+clique na barra
    void (*onFocusChanged)(void* context, bool focused);
    void (*onMouseDown)(void* context);       // clique na barra (antes de posicionar o cursor)
    void (*onWillPaste)(void* context);       // Cmd+V/Ctrl+V interceptado, antes de colar
};

// Cria o NSTextField como subview de parentNSView (o handle nativo do
// DPF: getWindow().getNativeWindowHandle(), que no macOS e a
// PuglWrapperView, uma NSView com isFlipped=YES).
// Retorna handle opaco (dono do campo + delegate) ou nullptr se falhar.
// Ja posiciona o campo dentro da barrinha desenhada.
void* createTextField(void* parentNSView, const TextFieldCallbacks& callbacks);

// Remove o campo da superview, limpa delegate/monitor de eventos e libera.
// Seguro chamar com nullptr. Depois disso nenhum callback e chamado.
void destroyTextField(void* handle);

// true se o campo ainda esta anexado exatamente em parentNSView.
// (O host pode recriar a view; nesse caso a UI destroi e cria de novo.)
bool textFieldIsAttached(void* handle, void* parentNSView);

// Reposiciona/redimensiona o campo a partir dos bounds (em points) da
// superview. Barato de chamar sempre: nao faz nada se nada mudou.
void layoutTextField(void* handle);

// Da foco de teclado ao campo (makeFirstResponder).
// makeKeyWindow=true tambem torna a janela do plugin a janela key:
// usado quando a pessoa clica de proposito (barra/area preta), pra
// garantir que Cmd+V/typing vao pro campo e nao pro FL. Na abertura
// automatica usamos false, pra nao roubar a janela do FL sem clique.
void focusTextField(void* handle, bool makeKeyWindow);

// Devolve o first responder pra view do plugin (Esc com barra vazia:
// as teclas voltam pro FL).
void resignTextField(void* handle);

void setTextFieldText(void* handle, const std::string& utf8);
std::string textFieldText(void* handle);
void setTextFieldReadOnly(void* handle, bool readOnly);

// Texto da area de transferencia (NSPasteboard geral), UTF-8, ou "".
std::string clipboardText();

// Comeca um arrasto de arquivo (NSDraggingSession com NSURL) a partir da
// view do plugin, pra soltar na playlist do FL / Finder.
// xPx/yPx sao coordenadas DPF (pixels, origem no topo-esquerda);
// scaleFactor e o backing scale (getWindow().getScaleFactor()).
// Precisa ser chamado durante o tratamento de um evento de mouse
// (onMotion do DPF serve: o NSEvent atual e o mouseDragged).
// Retorna false se nao havia evento de mouse utilizavel.
bool beginFileDrag(void* parentNSView, const std::string& filePath,
                   double xPx, double yPx, double scaleFactor);

// Abre o Finder com o arquivo selecionado (clique simples na logo).
void revealInFinder(const std::string& filePath);

// Pasta do binario do plugin (dladdr), ex.:
// .../DKSecretLink.vst3/Contents/MacOS
std::string moduleDir();

// Sobe um processo destacado, sem shell (posix_spawn).
bool spawnDetached(const std::string& exe, const std::vector<std::string>& args);

} // namespace DKMac

#endif // DK_SECRET_LINK_MAC_HPP_INCLUDED
