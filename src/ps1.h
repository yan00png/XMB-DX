#ifndef PS1_H
#define PS1_H
/* Aba de jogos de PS1 (Ember: https://github.com/Gageformer/Ember).
 * O Ember mora numa pasta (Ember/ember.elf, bios.bin, settings.txt, games/<jogo>/...). O jogo e escolhido pelo nome da
 * pasta, passado como argumento ao ember.elf. O IOP NAO pode ser reiniciado ao lancar (o Ember herda os drivers). */
#define PS1_MAX 64
void Ps1SetSelf(const char *argv0);      /* caminho deste programa (para "Exit Game" voltar para ca) */
void Ps1Scan(void);                      /* procura o Ember (USB, memory card 1 e 2) e lista os jogos */
int  Ps1Found(void);
const char *Ps1Where(void);              /* ex.: "USB: Ember/" */
const char *Ps1Info(void);               /* resumo da linha de configuracoes */
int  Ps1GameCount(void);
const char *Ps1GameName(int i);
const char *Ps1GameTags(int i);          /* "Multi-disc, Cheats" ou aviso */
int  Ps1BiosOk(void);
int  Ps1GameOk(int i);                   /* tem .cue/.bin */
const char *Ps1Check(int game);          /* NULL = pode lancar; senao o aviso a mostrar */
struct BootReq;
int  Ps1Launch(int game, struct BootReq *r, const char **err);   /* monta o pedido de boot do ember.elf */
/* paginas de configuracao: game = -1 (global, Ember/settings.txt) ou indice do jogo (games/<jogo>/settings.txt) */
void Ps1PageOpen(int game);
int  Ps1PageRows(int game);
const char *Ps1RowLabel(int game, int r);
const char *Ps1RowValue(int game, int r);
int  Ps1RowIcon(int game, int r);
int  Ps1RowCycle(int game, int r);       /* 0 = ok, 1 = indisponivel, < 0 = erro ao gravar */
#endif
