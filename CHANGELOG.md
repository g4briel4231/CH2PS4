# CH2PS4 / CH2GP4 Changelog

## 0.3.0-alpha.2 — CH2PS4 (test1)

- Renamed CLI, Win32 GUI and portable INI; retained legacy core under its original name.
- Experimental PKG output, combined output, standalone pack and validate-pkg.
- Uses bundled LibOrbisPkg via managed helper with validation before publication.
- GUI output format, original icon, clear log, success progress and process-tree cancellation.
- Optional offline vcpkg build from previously installed dependencies.
- Fixed the Windows C# custom-build input paths; Windows compilation succeeded.
- Standalone package generation passed 25/25 real LibOrbisPkg validations and reproduced the earlier package byte for byte.
- GUI combined export, cancellation and physical PS4 compatibility remain pending.
- Public source snapshot: GPL-3.0-only, third-party notices, and generated output/runtime exclusions.
- Added reconstructed LibForge and MidiCS UTF-8 library source with upstream license notices, pinned revision/file provenance, patches, and standalone build/test script.
- Windows .NET Framework 4.8 builds produced repeatable DLL hashes; 34/34 reference regression checks per implementation and six identical reference outputs including a real chart and the public API.
- CH2PS4 A/B CLI integration confirmed all ten GP4 payload files identical, 25/25 package checks, and identical PKG SHA-256 after normalizing the GP4 creation timestamp.
- No runtime binaries included; dependency redistribution audit and physical-console compatibility remain pending.

# Changelog

## 0.3.0-alpha.1 — GUI Update (test1)

- Interface Win32 nativa em CH2GP4GUI.exe; a CLI permanece CH2GP4.exe.
- CH2GP4.ini compartilhado, com prioridade de argumentos explícitos.
- Seletores nativos, drag and drop, inspect, convert, validate, doctor,
  opções de conversão, log e progresso indeterminado.
- GUI executa a CLI de modo assíncrono, sem shell e sem console visível.
- Encaminhamento de stdout/stderr redirecionados aos backends no Windows.
- Testes Linux: 51 nativos, 21 MIDI, 14 configurações, todos aprovados.
- Build e execução GUI no Windows ainda pendentes; sem cancelamento.

## 0.2.0-alpha.7 — Compatibility Update

### Adicionado
- Módulo MIDI nativo C++23 para reparar HARM2 sem marcadores de frase
  quando os intervalos de HARM1 cobrem integralmente as notas de HARM2
  e de HARM3, se presente.
- Reparo na cópia de trabalho, antes da importação pelo Onyx.
- Opção --no-repair-harm2 para manter o comportamento anterior.
- 21 testes isolados do módulo MIDI e três casos adicionais de integração.

### Compatibilidade
- Preserva o arquivo de entrada, letras, notas cantáveis e faixas não
  afetadas. Casos ambíguos permanecem sem alteração.
- Em The Emptiness Machine, foram inseridas 33 frases, cobrindo todas
  as 373 notas HARM2 e 217 notas HARM3; Magma C3 concluiu com sucesso
  sem fallback para VENUE escuro.
- Mantidas todas as correções vocais e de shortname da alpha.6.

### Validação
- 21 testes C++ isolados aprovados no Linux.
- Build Windows x64 concluída; conversão real utilizando a CLI nativa,
  Onyx e Magma C3 em modo require.
- MIDI normalizado byte a byte idêntico ao protótipo de reparo.
- Teste VENUE A/B: restaurar 23 comandos simultâneos não mudou o
  arquivo RBMID final; filtragem do Onyx e núcleo legado mantida.
- Usuário confirmou reprodução completa de The Emptiness Machine
  no Rock Band 4, sem problema durante carregamento ou encerramento.

### Limitações
- O reparo não resolve todas as possíveis falhas de compilação Magma.
- Não houve validação visual detalhada do VENUE nem teste separado de
  pontuação das três harmonias. A versão permanece alpha.
- Release privada de desenvolvimento; a revisão da origem, código
  correspondente e licenças dos componentes incorporados continua
  necessária antes de redistribuição pública.

## 0.2.0-alpha.6 — Vocal Update

### Adicionado
- Suporte a caracteres não ASCII nas letras vocais.
- Suporte ao marcador de elisão vocal (§).
- Reconhecimento de vocal_gender = male/female em song.ini.
- Prefixo cu_ opcional no argumento --shortname.
- Testes automatizados de gênero vocal e shortnames.

### Corrigido
- Codificação de letras durante a conversão RBMID.
- Preservação do gênero vocal após a conversão do Onyx.
- Validação dos shortnames finais gerados pelo núcleo legado.
- Tratamento do prefixo cu_ sem duplicação.

### Atualizado
- LibForge.dll.
- MidiCS.dll.
- Manifesto SHA-256 do núcleo legado.
- Documentação e versão interna da CLI.

### Verificação
- Compilação Windows x64 aprovada.
- Suíte de testes automatizados aprovada.
- Conversões reais verificadas com Onyx e o núcleo legado.
- Validação de melhorias vocais dentro do Rock Band 4.

### Problemas conhecidos
- Magma C3 pode recorrer ao black venue MIDI quando
  ocorre uma falha na compilação de frases de harmonia.

## 0.2.0-alpha.5 — Native C++23 (source)
- Reescrita da interface e orquestração Python em C++23.
- Processos externos com CreateProcessW (Windows) e fork/execv (Linux).
- Unicode e normalização de shortnames sem Python em runtime.
- ZIP via libarchive; GP4 XML via Expat; SHA-256 via OpenSSL.
- Núcleo v0.1 e distribuição Onyx CLI 20261111 preservados.
- Mantidos comandos e principais parâmetros da alpha.4.
- CMake, manifesto vcpkg e script Windows x64 com build, testes e instalação.
- 30 testes nativos aprovados no Linux, incluindo conversão simulada.
- Verificação SHA-256 dos 1.340 arquivos Onyx e sete arquivos núcleo; setup-onyx
  também testado com o ZIP completo do usuário no Linux.
- Build real Windows e execução real dos backends pendentes.
- Editor YAML restrito ao layout comum, sem suporte a YAML arbitrário.

## 0.2.0-alpha.4
- Onyx CLI 20261111 Windows x64 integrado com os 1.340 arquivos originais.
- Detecção automática do Onyx; --onyx opcional para override.
- setup-onyx para instalações alternativas, sem sobrescrita.
- Manifesto SHA-256 e verificação com doctor.
- 47 testes aprovados; conversão real em Windows continua pendente.

## 0.2.0-alpha.3
- Núcleo v0.1 e cinco DLLs agora incorporados, byte por byte.
- --legacy tornou-se opcional, mantido para override.
- Verificação de integridade SHA-256 e comando doctor.
- Ícone padrão próprio do CH2GP4 (512×512).
- 36 testes automatizados aprovados; execução real completa ainda pendente.

## 0.2.0-alpha.2
- Shortnames automáticos com base no título da música.
- Renomeação de caminhos e recursos RB3 em uma cópia antes de gerar o GP4.
- Opções --shortname e --keep-shortname.
- Verificação de nomes finais e referências MOGG/MIDI.
- 28 testes automatizados; confirmação real desta versão pendente.

## 0.2.0-alpha.1
- Importação de pastas e ZIPs CH/PS.
- Detecção e pré-validação de MIDI/CHART, metadados e áudio.
- Backend Onyx CLI automatizado, com intermediário RB3 temporário.
- Backend original CH2GP4 v0.1 reaproveitado.
- Validação dos recursos e referências GP4.
- Testes automatizados; conversão real externa ainda pendente.
