#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND   "DKmixx"
/* Sem o kanji no nome: o 愛 vive na logo da UI; nome ASCII escaneia limpo no FL. */
#define DISTRHO_PLUGIN_NAME    "DK Secret Link"
#define DISTRHO_PLUGIN_URI     "https://proddkmix.example/plugins/dk-secret-link"
#define DISTRHO_PLUGIN_CLAP_ID "com.dkmixx.dk-secret-link"

#define DISTRHO_PLUGIN_BRAND_ID  DKmx
#define DISTRHO_PLUGIN_UNIQUE_ID DKSL
/* AU (so macOS): aumu = MusicDevice, igual ao padrao que o DPF deduziria
   de MIDI-in + 0 entradas + 2 saidas (gerador, igual IS_SYNTH no VST3).
   Explicito pra nao mudar se algum define acima mudar. */
#define DISTRHO_PLUGIN_AU_TYPE   aumu

#define DISTRHO_PLUGIN_HAS_UI           1
#define DISTRHO_PLUGIN_IS_RT_SAFE       1
/* IS_SYNTH=1 so pra FL listar como gerador no Channel Rack (utilitario, silencio) */
#define DISTRHO_PLUGIN_IS_SYNTH         1
#define DISTRHO_PLUGIN_NUM_INPUTS       0
#define DISTRHO_PLUGIN_NUM_OUTPUTS      2
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT  1
#define DISTRHO_PLUGIN_WANT_MIDI_OUTPUT 0
#define DISTRHO_PLUGIN_WANT_PROGRAMS    0
#define DISTRHO_UI_USE_NANOVG           1
#define DISTRHO_UI_DEFAULT_WIDTH        560
#define DISTRHO_UI_DEFAULT_HEIGHT       620

#endif
