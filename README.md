
<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" alt="AuronSx1" width="200" />

# AuronSx1

### Emulador de PlayStation 1 para Android

Núcleo próprio em C · App nativo · Resolução até 4K · Save states

![Plataforma](https://img.shields.io/badge/plataforma-Android%207.0%2B-3DDC84?logo=android&logoColor=white)
![Arquitetura](https://img.shields.io/badge/arquitetura-arm64--v8a-red)
![Versão](https://img.shields.io/badge/vers%C3%A3o-v37-critical)
![Núcleo](https://img.shields.io/badge/n%C3%BAcleo-C-blue)

</div>

---

> ⚠️ O AuronSx1 **exige a sua própria BIOS** do PS1 (arquivo de 512 KB, por exemplo `SCPH1001.BIN`). Nenhuma BIOS, jogo ou código derivado de jogo acompanha este projeto. Use apenas jogos e BIOS que você tem o direito de usar.

---

## ✨ Recursos

### Emulação
- **CPU MIPS R3000A** em blocos pré-decodificados (threaded code), com salto exato de laços de espera
- **GTE completo** (geometria 3D)
- **GPU em software** com polígonos flat/gouraud/texturizados, CLUT 4/8/15 bpp, semitransparência, dithering, retângulos e linhas
- **Resolução interna de 240p até 4K**: renderização real, não imagem esticada
- Rasterização com **NEON** e **múltiplas threads**
- **Renderização widescreen** (campo de visão maior em jogos 3D)
- **SPU** com 24 vozes ADPCM, ADSR, pitch e **reverb**, em estéreo 44,1 kHz
- **CD-ROM** completo, com **XA-ADPCM** (música e vozes) e **CD-DA** (`.cue` e `.chd`)
- **MDEC** (vídeos FMV)
- Cartão de memória virtual de 128 KB, persistente e por jogo

### Formatos de disco
`.chd` · `.cue/.bin` (multi-faixa) · `.bin` (2352) · `.iso` (2048)

### App Android
- **Biblioteca em grade de capas**: escolha a pasta e todos os jogos aparecem (até 3 níveis de subpastas)
- **Controles na tela** multitoque com cruz de 8 direções, botões de face e ombros
- **Analógicos virtuais (DualShock)**, com botão para alternar entre D-pad e analógico
- **Editor de layout**: mova e redimensione cada botão (40% a 250%), com layouts separados para retrato e paisagem
- **Gamepad Bluetooth/USB**: os botões da tela somem ao conectar e voltam ao tocar na tela
- **Save states**: 10 slots por jogo, com miniatura, data e hora
- **Continuar de onde parou**: salvamento automático com diálogo ao abrir o jogo
- **Configurações por jogo**: segure o jogo na biblioteca para ajustar só ele
- **Velocidade de emulação de 1% a 300%**, com o som acompanhando sem mudar o tom
- **Boot rápido** (pula a vinheta da BIOS)
- **Proporção da tela**: 4:3, 16:9 ou preencher
- **Estatísticas na tela**: FPS, uso de CPU, GPU e resolução
- Funciona **em pé e deitado**, sem reiniciar o jogo ao girar
- Relatório de falhas integrado

---

## 📱 Requisitos

| Item | Requisito |
|---|---|
| Android | 7.0 ou superior (minSdk 24) |
| Arquitetura | arm64-v8a (também compila para x86_64) |
| Gráficos | OpenGL ES 2.0 |
| BIOS | Sua própria BIOS do PS1 (512 KB / 524288 bytes) |

---

## 🛠️ Como compilar

1. Abra a pasta `android/` no **Android Studio** (SDK 34, NDK e CMake 3.22.1).
2. O CMake compila o núcleo da pasta `emu/` automaticamente.
3. Rode em um aparelho arm64 ou em um emulador x86_64.

## 🚀 Como usar

1. Na primeira abertura, o app pede a **BIOS** e depois a **pasta dos jogos**. As duas escolhas ficam salvas.
2. Toque na capa de um jogo para jogar.
3. O botão **Voltar** abre o menu: continuar, salvar/carregar estado, trocar disco, trocar BIOS, reiniciar, sair.
4. Segure um jogo na biblioteca para abrir as configurações só dele.

**Controles com gamepad:** A = ✕, B = ○, X = □, Y = △, direcional/analógico, gatilhos, Start/Select.

**Onde ficam os saves:** `Android/data/com.personal.ps1emu/files/savestates/<Jogo> [<SERIAL>]/`

---

## 📂 Estrutura do projeto
