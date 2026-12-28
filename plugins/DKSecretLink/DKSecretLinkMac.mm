// DK Secret Link 愛 - camada macOS (ObjC++, sem ARC: o DPF compila
// sem -fobjc-arc, entao aqui e retain/release manual, igual ao resto).
//
// O ponto critico (pedido do DK): dentro do FL Studio no Mac, a
// pessoa clica na barrinha, cola com Cmd+V, digita e aperta Enter.
// Pra isso a barra e um NSTextField nativo de verdade, filho da NSView
// do DPF/pugl, e nao so desenho no NanoVG (desenho nao recebe tecla:
// o host fica com o foco e trata tudo como atalho dele).
//
// Defesas pro Cmd+V funcionar mesmo se o FL tentar ficar com o atalho:
//  1. campo nativo + first responder (caminho normal do AppKit: o
//     field editor recebe paste:/copy:/cut:/selectAll:);
//  2. clique na barra tambem torna a janela do plugin a janela key;
//  3. monitor local de eventos: se o nosso field editor esta focado e
//     chega Cmd+V/C/X/A/Z (ou Ctrl+V), a gente cola direto e engole o
//     evento, antes de qualquer menu do host consumir o atalho;
//  4. botao direito / Ctrl+clique na barra cola (igual Windows);
//  5. Enter com a barra vazia cola e baixa (logica ja existente na UI).
//
// Coordenadas/Retina: o DPF/pugl no Mac trabalha em PIXELS
// (points x backingScaleFactor; ver pugl-upstream/src/mac.m:
// nsRectFromPoints/eventLocation multiplicam pelo scale). Ja a NSView
// trabalha em POINTS. Por isso o campo e posicionado a partir dos
// bounds da superview em points (bounds.width / 560 = escala da UI em
// points), e nao a partir do getWidth() do DPF em pixels. A view do
// pugl e flipped (isFlipped=YES), entao y cresce pra baixo, igual ao
// desenho NanoVG; se um dia nao for, o layout compensa.

#import <Cocoa/Cocoa.h>

#include "DKSecretLinkMac.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <thread>

#include <dlfcn.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {

// Geometria da barrinha, igual ao desenho em DKSecretLinkUI.cpp
// (unidades logicas de 560x620; aqui viram points via escala).
const CGFloat kDesignWidth = 560.0;
const CGFloat kMargin = 24.0;
const CGFloat kBarHeight = 46.0;
const CGFloat kBarBottomGap = 30.0; // da base da barra ate a base da janela
const CGFloat kFieldInsetX = 13.0;  // respiro lateral dentro da barra
const CGFloat kFieldHeight = 24.0;
const CGFloat kFieldFontSize = 16.0;

NSColor* barBackgroundColor()
{
    return [NSColor colorWithSRGBRed:17.0 / 255.0
                               green:17.0 / 255.0
                                blue:20.0 / 255.0
                               alpha:1.0];
}

NSColor* barTextColor()
{
    return [NSColor colorWithSRGBRed:242.0 / 255.0
                               green:242.0 / 255.0
                                blue:242.0 / 255.0
                               alpha:1.0];
}

NSColor* barPlaceholderColor()
{
    return [NSColor colorWithSRGBRed:105.0 / 255.0
                               green:105.0 / 255.0
                                blue:112.0 / 255.0
                               alpha:1.0];
}

NSColor* barAccentColor()
{
    return [NSColor colorWithSRGBRed:235.0 / 255.0
                               green:40.0 / 255.0
                                blue:55.0 / 255.0
                               alpha:1.0];
}

NSString* nsString(const std::string& utf8)
{
    NSString* s = [NSString stringWithUTF8String:utf8.c_str()];
    return s != nil ? s : @"";
}

std::string utf8String(NSString* s)
{
    if (s == nil) return std::string();
    const char* c = [s UTF8String];
    return c != nullptr ? std::string(c) : std::string();
}

} // namespace

@class DKSecretLinkFieldOwner;

// NSTextField com os comportamentos que o campo padrao nao tem:
// clique ja foca mesmo com a janela inativa, botao direito cola
// (sem menu de contexto), Ctrl+clique idem.
@interface DKSecretLinkTextField : NSTextField {
    DKSecretLinkFieldOwner* _dkOwner; // assign: o dono e dono do campo
}
- (void)dkSetOwner:(DKSecretLinkFieldOwner*)owner;
@end

// Dono do campo: delegate, callbacks pra UI, monitor de Cmd+V,
// layout. E o objeto por tras do handle opaco do header.
@interface DKSecretLinkFieldOwner : NSObject <NSTextFieldDelegate> {
    DKSecretLinkTextField* _field; // retained
    DKMac::TextFieldCallbacks _callbacks;
    id _keyMonitor;                // retained (token do monitor local)
    BOOL _programmatic;            // mudanca de texto feita pela UI
    NSSize _lastBoundsSize;
    CGFloat _lastScale;
}
- (id)initWithCallbacks:(const DKMac::TextFieldCallbacks&)callbacks;
- (BOOL)attachToView:(NSView*)parent;
- (void)teardown;
- (BOOL)isAttachedToView:(NSView*)parent;
- (void)layoutField;
- (void)focusFieldMakingKeyWindow:(BOOL)makeKey;
- (void)resignField;
- (void)setFieldText:(NSString*)text;
- (NSString*)fieldText;
- (void)setFieldReadOnly:(BOOL)readOnly;
// vindos do campo
- (void)dkFieldMouseDown:(NSEvent*)event;
- (void)dkFieldRightClickPaste;
@end

@implementation DKSecretLinkTextField

- (void)dkSetOwner:(DKSecretLinkFieldOwner*)owner
{
    _dkOwner = owner;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
    (void)event;
    return YES; // primeiro clique ja foca/posiciona, mesmo janela inativa
}

- (void)mouseDown:(NSEvent*)event
{
    if (([event modifierFlags] & NSEventModifierFlagControl) != 0) {
        [_dkOwner dkFieldRightClickPaste]; // Ctrl+clique = botao direito = colar
        return;
    }
    // Torna a janela key + foca + avisa a UI (que pode limpar o nome do
    // arquivo pronto) ANTES do super posicionar o cursor/selecionar.
    [_dkOwner dkFieldMouseDown:event];
    [super mouseDown:event];
}

- (void)rightMouseDown:(NSEvent*)event
{
    (void)event;
    [_dkOwner dkFieldRightClickPaste]; // sem menu: botao direito cola o link
}

- (NSMenu*)menuForEvent:(NSEvent*)event
{
    (void)event;
    return nil; // sem menu de contexto na barrinha
}

@end

@implementation DKSecretLinkFieldOwner

- (id)initWithCallbacks:(const DKMac::TextFieldCallbacks&)callbacks
{
    self = [super init];
    if (self == nil) return nil;
    _callbacks = callbacks;
    _field = nil;
    _keyMonitor = nil;
    _programmatic = NO;
    _lastBoundsSize = NSMakeSize(0.0, 0.0);
    _lastScale = 0.0;
    return self;
}

- (void)dealloc
{
    [self teardown];
    [super dealloc];
}

- (BOOL)attachToView:(NSView*)parent
{
    if (parent == nil) return NO;

    DKSecretLinkTextField* field =
        [[DKSecretLinkTextField alloc] initWithFrame:NSMakeRect(0.0, 0.0, 10.0, 10.0)];
    if (field == nil) return NO;
    _field = field; // retained pelo alloc

    [field dkSetOwner:self];
    [field setDelegate:self];
    [field setBordered:NO];
    [field setBezeled:NO];
    [field setDrawsBackground:YES];
    [field setBackgroundColor:barBackgroundColor()];
    [field setTextColor:barTextColor()];
    [field setFocusRingType:NSFocusRingTypeNone]; // a borda e a da barra desenhada
    [field setAlignment:NSTextAlignmentLeft];
    [field setEditable:YES];
    [field setSelectable:YES];
    [field setAutoresizingMask:NSViewNotSizable]; // layout manual (idle/resize)

    // Linha unica que rola na horizontal, igual ES_AUTOHSCROLL do Windows:
    // link comprido nao quebra nem encolhe a fonte, so desliza.
    NSCell* cell = [field cell];
    [cell setScrollable:YES];
    [cell setWraps:NO];
    [cell setLineBreakMode:NSLineBreakByClipping];

    [parent addSubview:field]; // depois do drawView do pugl: fica por cima
    _lastBoundsSize = NSMakeSize(0.0, 0.0);
    _lastScale = 0.0;
    [self layoutField];
    [self installKeyMonitor];
    return YES;
}

- (void)teardown
{
    if (_keyMonitor != nil) {
        [NSEvent removeMonitor:_keyMonitor];
        [_keyMonitor release];
        _keyMonitor = nil;
    }
    if (_field != nil) {
        [_field setDelegate:nil];
        [_field dkSetOwner:nil];
        [_field removeFromSuperview];
        [_field release];
        _field = nil;
    }
    // Nenhum callback depois daqui: a UI pode morrer em seguida.
    _callbacks.context = nullptr;
    _callbacks.onTextChanged = nullptr;
    _callbacks.onEnter = nullptr;
    _callbacks.onEscape = nullptr;
    _callbacks.onRightClickPaste = nullptr;
    _callbacks.onFocusChanged = nullptr;
    _callbacks.onMouseDown = nullptr;
    _callbacks.onWillPaste = nullptr;
}

- (BOOL)isAttachedToView:(NSView*)parent
{
    return _field != nil && parent != nil && [_field superview] == parent;
}

- (void)layoutField
{
    if (_field == nil) return;
    NSView* parent = [_field superview];
    if (parent == nil) return;
    const NSRect bounds = [parent bounds]; // points, nao pixels
    if (bounds.size.width <= 0.0 || bounds.size.height <= 0.0) return;
    if (NSEqualSizes(bounds.size, _lastBoundsSize)) return;
    _lastBoundsSize = bounds.size;

    const CGFloat scale = bounds.size.width / kDesignWidth;
    const CGFloat margin = kMargin * scale;
    const CGFloat barH = kBarHeight * scale;
    const CGFloat barW = bounds.size.width - margin * 2.0;
    const CGFloat barYFromTop = bounds.size.height - kBarBottomGap * scale - barH;

    const CGFloat fieldH = kFieldHeight * scale;
    const CGFloat fieldX = margin + kFieldInsetX * scale;
    const CGFloat fieldW = barW - kFieldInsetX * 2.0 * scale;
    CGFloat fieldY = barYFromTop + (barH - fieldH) * 0.5;
    if (![parent isFlipped]) {
        // Superview nao-flipped: y nasce embaixo. (A do pugl e flipped;
        // isto e so pra nao quebrar se o host mudar a view.)
        fieldY = bounds.size.height - fieldY - fieldH;
    }
    [_field setFrame:NSMakeRect(fieldX, fieldY,
                                fieldW > 10.0 ? fieldW : 10.0,
                                fieldH > 10.0 ? fieldH : 10.0)];

    if (std::fabs(scale - _lastScale) > 0.01) {
        _lastScale = scale;
        NSFont* font = [NSFont systemFontOfSize:kFieldFontSize * scale];
        [_field setFont:font];
        // Placeholder cinza, mesmo texto do Windows.
        NSDictionary* attrs = [NSDictionary dictionaryWithObjectsAndKeys:
            barPlaceholderColor(), NSForegroundColorAttributeName,
            font, NSFontAttributeName,
            nil];
        NSAttributedString* placeholder =
            [[NSAttributedString alloc]
                initWithString:@"cola o link do YouTube e aperta Enter"
                    attributes:attrs];
        [_field setPlaceholderAttributedString:placeholder];
        [placeholder release];
    }
}

- (void)focusFieldMakingKeyWindow:(BOOL)makeKey
{
    if (_field == nil) return;
    NSWindow* window = [_field window];
    if (window == nil) return;
    if (makeKey && ![window isKeyWindow])
        [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:_field];
}

- (void)resignField
{
    if (_field == nil) return;
    NSWindow* window = [_field window];
    NSView* parent = [_field superview];
    if (window != nil && parent != nil)
        [window makeFirstResponder:parent]; // teclas voltam pro pugl/FL
}

- (void)setFieldText:(NSString*)text
{
    if (_field == nil) return;
    _programmatic = YES;
    NSText* editor = [_field currentEditor];
    if (editor != nil && [editor isKindOfClass:[NSTextView class]]) {
        // Editando: mexe direto no field editor, senao o setStringValue
        // pode nao refletir no texto visivel/selecao.
        NSTextView* textView = (NSTextView*)editor;
        [textView setString:text];
        [textView setSelectedRange:NSMakeRange([text length], 0)];
    } else {
        [_field setStringValue:text];
    }
    _programmatic = NO;
}

- (NSString*)fieldText
{
    if (_field == nil) return @"";
    NSText* editor = [_field currentEditor];
    if (editor != nil)
        return [editor string];
    return [_field stringValue];
}

- (void)setFieldReadOnly:(BOOL)readOnly
{
    if (_field == nil) return;
    // Somente-leitura mas selecionavel: da pra copiar o nome do arquivo.
    [_field setEditable:readOnly ? NO : YES];
    [_field setSelectable:YES];
}

// ------------------------------------------------------ eventos do campo

- (void)dkFieldMouseDown:(NSEvent*)event
{
    (void)event;
    // Clique de proposito na barra: janela key + first responder,
    // pra digitar/Cmd+V irem pro campo e nao pros atalhos do FL.
    [self focusFieldMakingKeyWindow:YES];
    if (_callbacks.onMouseDown != nullptr)
        _callbacks.onMouseDown(_callbacks.context);
}

- (void)dkFieldRightClickPaste
{
    [self focusFieldMakingKeyWindow:YES];
    if (_callbacks.onRightClickPaste != nullptr)
        _callbacks.onRightClickPaste(_callbacks.context);
}

// ------------------------------------------------------ NSTextFieldDelegate

- (void)controlTextDidChange:(NSNotification*)notification
{
    (void)notification;
    if (_programmatic) return;
    if (_callbacks.onTextChanged != nullptr)
        _callbacks.onTextChanged(_callbacks.context);
}

- (void)controlTextDidBeginEditing:(NSNotification*)notification
{
    id editor = [notification object];
    if ([editor isKindOfClass:[NSTextView class]])
        [(NSTextView*)editor setInsertionPointColor:barAccentColor()];
    if (_callbacks.onFocusChanged != nullptr)
        _callbacks.onFocusChanged(_callbacks.context, true);
}

- (void)controlTextDidEndEditing:(NSNotification*)notification
{
    (void)notification;
    if (_callbacks.onFocusChanged != nullptr)
        _callbacks.onFocusChanged(_callbacks.context, false);
}

- (BOOL)control:(NSControl*)control
       textView:(NSTextView*)textView
doCommandBySelector:(SEL)commandSelector
{
    (void)control;
    (void)textView;
    if (commandSelector == @selector(insertNewline:)
        || commandSelector == @selector(insertNewlineIgnoringFieldEditor:)) {
        if (_callbacks.onEnter != nullptr)
            _callbacks.onEnter(_callbacks.context);
        return YES;
    }
    if (commandSelector == @selector(cancelOperation:)) {
        if (_callbacks.onEscape != nullptr)
            _callbacks.onEscape(_callbacks.context);
        return YES;
    }
    if (commandSelector == @selector(insertTab:)
        || commandSelector == @selector(insertBacktab:)) {
        return YES; // Tab nao tira o foco da barrinha
    }
    // Todo o resto (apagar, setas, Cmd+A/V/X/C via field editor etc.)
    // segue o comportamento padrao do AppKit: nao interceptar.
    return NO;
}

// ------------------------------------------------------ monitor de Cmd+V
//
// Rede de seguranca: se o menu/atalhos do FL consumirem Cmd+V antes do
// field editor, colar nao funciona (foi o bug do Windows, em outra
// forma). O monitor local ve o evento antes da entrega a janela; so
// age se o NOSSO field editor esta focado, e engole so esses atalhos.
// Fora disso devolve o evento intacto: nao mexe em nada do FL.

- (NSTextView*)focusedEditor
{
    if (_field == nil) return nil;
    NSWindow* window = [_field window];
    if (window == nil) return nil;
    id firstResponder = [window firstResponder];
    if (firstResponder == _field) {
        NSText* editor = [window fieldEditor:NO forObject:_field];
        if (editor != nil && [editor isKindOfClass:[NSTextView class]])
            return (NSTextView*)editor;
        return nil;
    }
    if ([firstResponder isKindOfClass:[NSTextView class]]
        && ([(NSTextView*)firstResponder delegate] == (id)_field
            // durante a edicao o field editor vira subview do campo
            || [(NSView*)firstResponder superview] == (NSView*)_field))
        return (NSTextView*)firstResponder;
    return nil;
}

- (NSEvent*)handleKeyEvent:(NSEvent*)event
{
    if ([event type] != NSEventTypeKeyDown) return event;
    const NSUInteger mods = [event modifierFlags]
        & NSEventModifierFlagDeviceIndependentFlagsMask;
    const BOOL cmd = (mods & NSEventModifierFlagCommand) != 0;
    const BOOL ctrl = (mods & NSEventModifierFlagControl) != 0;
    const BOOL shift = (mods & NSEventModifierFlagShift) != 0;
    if (cmd == ctrl) return event; // nem um, nem os dois: nao e nosso caso

    NSString* chars = [[event charactersIgnoringModifiers] lowercaseString];
    if ([chars length] != 1) return event;
    const unichar c = [chars characterAtIndex:0];

    const BOOL isPaste = (c == 'v'); // Cmd+V e tambem Ctrl+V (costume do Windows)
    const BOOL isSelectAll = cmd && (c == 'a');
    const BOOL isCopy = cmd && (c == 'c');
    const BOOL isCut = cmd && (c == 'x');
    const BOOL isUndoRedo = cmd && (c == 'z');
    if (!isPaste && !isSelectAll && !isCopy && !isCut && !isUndoRedo)
        return event;

    if (_field == nil || [event window] != [_field window]) return event;
    NSTextView* editor = [self focusedEditor];
    if (editor == nil) return event; // foco nao e nosso: nao tocar

    if (isPaste) {
        if (_callbacks.onWillPaste != nullptr)
            _callbacks.onWillPaste(_callbacks.context);
        [editor paste:nil];
    } else if (isSelectAll) {
        [editor selectAll:nil];
    } else if (isCopy) {
        [editor copy:nil];
    } else if (isCut) {
        [editor cut:nil];
    } else { // undo/redo
        NSUndoManager* undoManager = [editor undoManager];
        if (undoManager == nil) return event;
        if (shift) [undoManager redo];
        else [undoManager undo];
    }
    return nil; // engole: ja tratamos, menu do host nao ve
}

- (void)installKeyMonitor
{
    if (_keyMonitor != nil) return;
    // Captura o ponteiro cru, sem reter: o monitor e removido no
    // teardown antes do dono ser liberado, e so dispara na thread
    // principal. Assim nao cria ciclo de retain dono <-> monitor.
    void* rawOwner = (void*)self;
    _keyMonitor = [[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
        handler:^NSEvent*(NSEvent* event) {
            DKSecretLinkFieldOwner* owner = (DKSecretLinkFieldOwner*)rawOwner;
            return [owner handleKeyEvent:event];
        }] retain];
}

@end

// Fonte do arrasto de arquivo: so copia, igual ao OLE do Windows.
@interface DKSecretLinkDragSource : NSObject <NSDraggingSource>
@end

@implementation DKSecretLinkDragSource

- (NSDragOperation)draggingSession:(NSDraggingSession*)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context
{
    (void)session;
    (void)context;
    return NSDragOperationCopy;
}

@end

namespace DKMac {

void* createTextField(void* parentNSView, const TextFieldCallbacks& callbacks)
{
    NSView* parent = (NSView*)parentNSView;
    if (parent == nil) return nullptr;
    DKSecretLinkFieldOwner* owner =
        [[DKSecretLinkFieldOwner alloc] initWithCallbacks:callbacks];
    if (owner == nil) return nullptr;
    if (![owner attachToView:parent]) {
        [owner release];
        return nullptr;
    }
    return (void*)owner; // retained: destroyTextField libera
}

void destroyTextField(void* handle)
{
    if (handle == nullptr) return;
    DKSecretLinkFieldOwner* owner = (DKSecretLinkFieldOwner*)handle;
    [owner teardown];
    [owner release];
}

bool textFieldIsAttached(void* handle, void* parentNSView)
{
    if (handle == nullptr) return false;
    DKSecretLinkFieldOwner* owner = (DKSecretLinkFieldOwner*)handle;
    return [owner isAttachedToView:(NSView*)parentNSView] == YES;
}

void layoutTextField(void* handle)
{
    if (handle == nullptr) return;
    [(DKSecretLinkFieldOwner*)handle layoutField];
}

void focusTextField(void* handle, bool makeKeyWindow)
{
    if (handle == nullptr) return;
    [(DKSecretLinkFieldOwner*)handle
        focusFieldMakingKeyWindow:makeKeyWindow ? YES : NO];
}

void resignTextField(void* handle)
{
    if (handle == nullptr) return;
    [(DKSecretLinkFieldOwner*)handle resignField];
}

void setTextFieldText(void* handle, const std::string& utf8)
{
    if (handle == nullptr) return;
    [(DKSecretLinkFieldOwner*)handle setFieldText:nsString(utf8)];
}

std::string textFieldText(void* handle)
{
    if (handle == nullptr) return std::string();
    return utf8String([(DKSecretLinkFieldOwner*)handle fieldText]);
}

void setTextFieldReadOnly(void* handle, bool readOnly)
{
    if (handle == nullptr) return;
    [(DKSecretLinkFieldOwner*)handle setFieldReadOnly:readOnly ? YES : NO];
}

std::string clipboardText()
{
    NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];
    NSString* text = [pasteboard stringForType:NSPasteboardTypeString];
    return utf8String(text);
}

bool beginFileDrag(void* parentNSView, const std::string& filePath,
                   double xPx, double yPx, double scaleFactor)
{
    NSView* parent = (NSView*)parentNSView;
    if (parent == nil || filePath.empty()) return false;

    // O arrasto precisa nascer de um evento de mouse de verdade.
    // Chamado do onMotion do DPF, o evento atual e o mouseDragged que
    // o pugl esta despachando. Sem evento utilizavel, nao inventa um
    // sintetico (sessao de arrasto com evento falso costuma falhar).
    NSEvent* event = [NSApp currentEvent];
    if (event == nil) return false;
    const NSEventType type = [event type];
    if (type != NSEventTypeLeftMouseDragged && type != NSEventTypeLeftMouseDown)
        return false;

    NSString* path = nsString(filePath);
    NSURL* url = [NSURL fileURLWithPath:path];
    if (url == nil) return false;

    // NSURL como pasteboard writer escreve o mesmo que arrastar do
    // Finder (public.file-url / nomes de arquivo): e o que a playlist
    // do FL espera receber.
    NSDraggingItem* item = [[NSDraggingItem alloc] initWithPasteboardWriter:url];
    if (item == nil) return false;

    NSImage* icon = [[NSWorkspace sharedWorkspace] iconForFile:path];
    NSImage* dragImage = icon != nil ? [[icon copy] autorelease] : nil;
    const CGFloat imageSide = 48.0;
    if (dragImage != nil)
        [dragImage setSize:NSMakeSize(imageSide, imageSide)];

    // DPF em pixels -> view em points.
    const double scale = scaleFactor > 0.0 ? scaleFactor : 1.0;
    const CGFloat xPt = (CGFloat)(xPx / scale);
    const CGFloat yPt = (CGFloat)(yPx / scale);
    const NSRect bounds = [parent bounds];
    CGFloat frameY = yPt - imageSide * 0.5;
    if (![parent isFlipped])
        frameY = bounds.size.height - yPt - imageSide * 0.5;
    [item setDraggingFrame:NSMakeRect(xPt - imageSide * 0.5, frameY,
                                      imageSide, imageSide)
                  contents:dragImage];

    // Um fonte so pro processo inteiro (pequeno, vive ate o FL fechar);
    // a sessao de arrasto nao retem a fonte de forma garantida.
    static DKSecretLinkDragSource* dragSource = nil;
    if (dragSource == nil)
        dragSource = [[DKSecretLinkDragSource alloc] init];

    NSDraggingSession* session =
        [parent beginDraggingSessionWithItems:[NSArray arrayWithObject:item]
                                        event:event
                                       source:dragSource];
    [item release];
    if (session == nil) return false;
    [session setAnimatesToStartingPositionsOnCancelOrFail:YES];
    return true;
}

void revealInFinder(const std::string& filePath)
{
    if (filePath.empty()) return;
    NSURL* url = [NSURL fileURLWithPath:nsString(filePath)];
    if (url == nil) return;
    [[NSWorkspace sharedWorkspace]
        activateFileViewerSelectingURLs:[NSArray arrayWithObject:url]];
}

namespace {
void moduleAnchor() {}
} // namespace

std::string moduleDir()
{
    Dl_info info;
    std::memset(&info, 0, sizeof(info));
    if (dladdr((void*)&moduleAnchor, &info) == 0 || info.dli_fname == nullptr)
        return std::string();
    const std::string path(info.dli_fname);
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

bool spawnDetached(const std::string& exe, const std::vector<std::string>& args)
{
    std::vector<char*> argv;
    argv.reserve(args.size() + 2);
    argv.push_back(const_cast<char*>(exe.c_str()));
    for (const std::string& arg : args)
        argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);

    // Sem shell, sem herdar terminal: entrada/saida pro /dev/null,
    // igual CREATE_NO_WINDOW do Windows.
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

    pid_t pid = 0;
    const int result = posix_spawn(&pid, exe.c_str(), &actions, nullptr,
                                   argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (result != 0) return false;

    // Colhe o filho quando ele terminar, pra nao deixar zumbi dentro
    // do processo do FL (que fica aberto por horas).
    try {
        std::thread([pid]() {
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        }).detach();
    } catch (...) {
        // Sem thread de colheita o motor roda igual; so sobra o zumbi.
    }
    return true;
}

} // namespace DKMac
