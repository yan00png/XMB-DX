# XMB-DX

Uma interface no estilo do XMB do PS3 para o **PlayStation 2**, escrita em C com o ps2dev (gsKit). Todo o visual e o som
(ícones, fonte, música ambiente, efeitos e a abertura) são **gerados por código** na inicialização, sem carregar imagens nem áudio.

> Estado: **alfa**. Muita coisa ainda não foi emplementado.

## O que tem
- **Vídeo:** 480i (4:3), 480p (16:9 ou 4:3) e 1080i (16:9), com confirmação ao trocar de modo (volta sozinho se a tela não aparecer).
- **Abertura** inspirada na primeira tela de boot do PS3 e fundo com fita animada; som de abertura e música gerados por código.
- **Menu em categorias com submenus** (como o XMB): Settings, Photo, Music, Video, Game, PS1, PS2, Apps, Network.
- **Armazenamento:** USB (FAT32/exFAT), memory card 1/2, **MX4SIO** e **HD interno** (exFAT e APA/PFS), com navegador de arquivos.
- **Boot de ELF** (loader residente em `0x90000`, sem limite de tamanho do ELF).
- **PS1:** aba para o [Ember](https://github.com/Gageformer/Ember) (lista os jogos de `Ember/games/`, edita o `settings.txt` global e por jogo).
- **PS2:** aba para o [Neutrino](https://github.com/ps2max32/neutrino) (ISOs em `DVD/` e `CD/`, opções de vídeo, compatibilidade e cartões virtuais).
- **Apps:** lista os `.elf` de `APPS/` e dá boot neles.
- **Salvamento assíncrono** das configurações (thread própria, sem travar a interface).

## Como compilar
Precisa do toolchain [ps2dev](https://github.com/ps2dev/ps2dev) (testado com v2.0.0).
```sh
cp env.example.sh env.sh   # ajuste PS2DEV se necessario
. ./env.sh
make          # gera xmb.elf (compila antes o loader/loader.elf e o embute)
```
Teste no PC da parte procedural (ícones, fonte, música): `gcc -O2 -o host_test tools/host_test.c src/procgen.c -lm && ./host_test`.

## Estrutura de pastas nos dispositivos
```
APPS/                     # .elf (e subpastas) listados na aba Apps
Ember/ember.elf           # + bios.bin, settings.txt, games/<jogo>/...
neutrino/neutrino.elf     # + modules/, config/   (ou Neutrino/, NEUTRINO/, APPS/neutrino/)
DVD/  CD/                 # .iso para o Neutrino
VMC/                      # cartões virtuais (.bin) para o Neutrino
```
O Ember é procurado em USB, MX4SIO, HD (exFAT e APA `__common`) e memory cards; o Neutrino em USB, MX4SIO, HD exFAT e memory card 1.

## Controles
◀ ▶ categoria · ▲ ▼ item · ✕ confirma · ○ volta · △ opções do jogo (abas PS1/PS2).

## Limitações conhecidas
- Não testado em todos os consoles/dispositivos; MX4SIO e HD interno dependem de drivers do ps2sdk master.
- Se o MX4SIO estiver ligado, o memory card 2 fica indisponível (mesmo slot).
- Ember em partição APA e Neutrino lendo `config/`/`modules/` do memory card ainda não foram validados.
- Fotos, músicas e vídeos: por enquanto só a navegação de arquivos.

Veja `THIRD_PARTY.md` para créditos e licenças de componentes de terceiros. A licença do código próprio deste repositório ainda não foi definida.
