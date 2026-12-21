# Modelos 3D do NEXUS RACING

## Carros do jogador
- `models/lamborghini_centenario_lp-770_interior_sdc.glb` — Centenario LP-770.
- `models/fictional_supercar_-_v12_goblin.glb` — V12 Goblin, com quatro nós de roda nomeados para giro e esterçamento.

O V12 possui um plano auxiliar chamado `car_shadow`, muito maior que a carroceria. O importador o ignora para que a escala do carro seja calculada pelo corpo real do veículo, mantendo o envelope do motor (2,05 × 1,55 × 4,65 m).

## Downtown City 3D
O pacote Standard do Downtown City MegaKit contém três edifícios convertidos para GLB:
- `models/city/apartment_block.glb`
- `models/city/highrise.glb`
- `models/city/corner_shop.glb`

Os prédios são escalados a partir das dimensões do veículo. A cidade usa chunks de 180 m em buffer circular; novos trechos são criados conforme o carro avança, formando uma avenida urbana contínua. O pacote mantém a resolução original das texturas base-color.

Para adicionar o pacote ao build, envie os quatro arquivos `nexus-racing-city-v12-assets.zip.part-00` a `part-03` para `assets-pack/`. O workflow os reúne e extrai antes de compilar.
Consulte `ASSET_CREDITS.md` para autores, fontes e licenças.
