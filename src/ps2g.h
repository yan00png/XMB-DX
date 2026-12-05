#ifndef PS2G_H
#define PS2G_H
/* Aba de jogos de PS2 (Neutrino: https://github.com/ps2max32/neutrino). O Neutrino nao tem interface propria: este modulo
 * monta a linha de comando (-dvd=usb:..., -gsm=, -gc=, -mc0=, -logo, -dbc) e le/grava as opcoes em <pasta do neutrino>/xmb-games.cfg.
 * Jogos: arquivos .iso em DVD/ e CD/ na raiz do pen-drive (mesmo layout do OPL); cartoes virtuais: VMC/ (.bin).
 * O IOP NAO e reiniciado ao lancar: o neutrino.elf le config/ e modules/ pelos drivers de USB ja carregados. */
#define PS2G_MAX 300
struct BootReq;
void Ps2Scan(void);
int  Ps2Found(void);
const char *Ps2Where(void);
const char *Ps2Info(void);
int  Ps2GameCount(void);
const char *Ps2GameName(int i);      /* nome de exibicao (sem ".iso" nem o prefixo de ID do OPL) */
const char *Ps2GameTags(int i);
const char *Ps2Check(int game);      /* NULL = pode lancar */
int  Ps2Launch(int game, struct BootReq *r, const char **err);
/* paginas de opcoes: game = -1 (padroes globais) ou indice do jogo */
void Ps2PageOpen(int game);
int  Ps2PageRows(int game);
const char *Ps2RowLabel(int game, int r);
const char *Ps2RowValue(int game, int r);
int  Ps2RowIcon(int game, int r);
int  Ps2RowCycle(int game, int r);   /* 0 = ok, 1 = indisponivel, < 0 = erro ao gravar */
#endif
