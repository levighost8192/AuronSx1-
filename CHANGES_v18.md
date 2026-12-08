# ps1emu v18 — analógico virtual (DualShock) com botão alternador D-pad ⇄ analógico

Base: v17. **Entre Select e Start há agora um botão redondo pequeno**: tocar alterna entre **D-pad** e **analógicos**; tocar de novo volta ao D-pad.
O ícone mostra o modo atual (cruz = D-pad; círculo com bolinha = analógico). A escolha fica salva (preferência `analog`).

## Na tela
- **Modo analógico:** a cruz some e entram **dois analógicos**: o esquerdo no lugar da cruz e o direito perto dos símbolos (paisagem: logo à esquerda deles;
  retrato: na faixa livre acima dos botões). Botões (símbolos, L1/L2/R1/R2, Select/Start) continuam normais.
- Estilo DuckStation: linhas finas translúcidas; a bolinha acompanha o dedo e a posição é relativa ao centro do analógico (fixo); zona morta mínima.
- Multitoque: cada analógico segue o seu próprio dedo, e dá para apertar botões ao mesmo tempo. O dedo que alterna não aciona outros botões.
- Layout: Select/Start foram afastados um pouco (paisagem) ou empilhados com o botão redondo no meio (retrato). Verificado por simulação de geometria em
  4 tamanhos (sem sobreposição de áreas de toque); ver `ANALOGICO_previa_*.png` (montagem do layout, não captura do app; o círculo verde é o botão alternador).

## No núcleo (`emu/sio.c`) — antes só existia controle digital
- Novo **DualShock**: no modo analógico o jogo vê ID `0x73` + 6 bytes (botões, RX RY LX LY; 0x80 = centro). Entende o modo de configuração (`0x43/44/45/46/47/4C/4D`,
  ID `0xF3`) que os jogos usam para ligar/travar o analógico ou voltar ao digital; vibração é aceita e ignorada. Começa em modo analógico (como o DuckStation).
- Modo **D-pad = controle digital comum, exatamente como antes** (a BIOS gera o mesmo quadro bit a bit).
- **Para o analógico nunca ficar mudo:** se o jogo não conversa com o DualShock (nunca entrou no modo de configuração) ou colocou o controle em modo digital,
  o analógico esquerdo também aciona a cruz (limiar 50%). Jogos que usam analógico de verdade ignoram isso.
- L3/R3 existem só no modo analógico.
- API: `psx_set_pad_type`, `psx_set_sticks`, `psx_pad_mode`; JNI `Native.setPadType/setSticks`; `Pad.setAnalog/setTouchSticks/setHwSticks`.

## Gamepad físico (Bluetooth/USB)
Modo analógico: analógico esquerdo = esquerdo do PS1, direito (Z/RZ) = direito, hat = cruz, THUMBL/THUMBR = L3/R3. Modo D-pad: igual a antes (analógico esquerdo faz a cruz).
**Correção de bug existente:** os eixos do gamepad sobrescreviam as teclas (mover o analógico soltava o botão pressionado); agora são estados separados.

## Verificação
- `tests/padtest.c` (sem BIOS): 20 verificações do protocolo (+1 de modo) (digital 0x41; DualShock 0x73/0xF3; respostas de 43/44/45/46/47/4C/4D conforme psx-spx; ACKs; modos;
  reset). Rodar: `gcc -O1 -Iemu tests/padtest.c emu/sio.c -o padtest && ./padtest` → "TODOS OS TESTES PASSARAM".
- Quadro da BIOS a 720p idêntico ao da v16; `native-lib.cpp` compila com o `jni.h` real; Java sem erros próprios (checado sem o android.jar).
- **Não testado no aparelho nem com jogos reais** (sem SDK/ROMs aqui). Pontos a observar: sensação/tamanho dos analógicos, e jogos que travam o modo (Ape Escape etc.).

## Limites
Sem L3/R3 na tela (só gamepad físico); vibração ignorada; o botão Analog do controle real (LED) não existe separado: o botão redondo troca o *tipo* de controle
(digital ⇄ DualShock) e o jogo pode, se pedir, trocar o modo do DualShock sozinho.
