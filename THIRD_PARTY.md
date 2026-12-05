# Creditos e componentes de terceiros

| Componente | Origem | Licenca | Uso |
|---|---|---|---|
| Drivers USB/BDM embutidos (`src/irx/usbd.c`, `bdm.c`, `bdmfs_fatfs.c`, `usbmass_bd.c`, `iomanX.c`, `fileXio.c`, `libsd.c`, `audsrv.c`) e a logica dos modos de video 480i/480p/1080i | [yan00png/Metroid-zero-mission-DX](https://github.com/yan00png/Metroid-zero-mission-DX) | MIT (`licenses/MIT-Metroid-zero-mission-DX.txt`) | armazenamento USB e video |
| Modulos de IOP `sio2man`, `padman`, `mcman`, `mcserv`, `mx4sio_bd`, `ata_bd`, `ps2dev9`, `ps2hdd-bdm`, `ps2fs` (`src/irx/*.c`) | [ps2dev/ps2sdk](https://github.com/ps2dev/ps2sdk) (os quatro primeiros e o `mx4sio_bd` compilados do master) | AFL-2.0 (veja o repositorio do ps2sdk) | controle, memory card, MX4SIO e HD interno |
| Arquitetura do carregador residente (`loader/`) e ordem de carga dos drivers | inspirada em [israpps/wLaunchELF_ISR](https://github.com/israpps/wLaunchELF_ISR) e [saildot4k/wLaunchELF_R3Z](https://github.com/saildot4k/wLaunchELF_R3Z); o codigo foi escrito do zero | - | boot de ELF, MX4SIO, HD |
| Ember (PS1) | [Gageformer/Ember](https://github.com/Gageformer/Ember) | ver o repositorio | **nao incluido**: este projeto so o executa a partir da sua pasta `Ember/` |
| Neutrino (PS2) | [ps2max32/neutrino](https://github.com/ps2max32/neutrino) | ver o repositorio | **nao incluido**: este projeto so o executa a partir da sua pasta `neutrino/` |

A BIOS de PS1 (`bios.bin`) e as imagens de jogos **nao** fazem parte deste repositorio.
