# Pacotes de assets do NEXUS RACING

O pacote de cidade + carros é dividido em quatro partes para respeitar o limite de upload do GitHub pelo navegador.

Envie **as quatro partes sem renomear** para esta pasta:
- `nexus-racing-city-v12-assets.zip.part-00`
- `nexus-racing-city-v12-assets.zip.part-01`
- `nexus-racing-city-v12-assets.zip.part-02`
- `nexus-racing-city-v12-assets.zip.part-03`

O script `tools/unpack_asset_packs.sh` junta as partes em ordem, valida o ZIP e extrai o pacote antes da compilação Android.

O pacote instala estes modelos:
- `models/lamborghini_centenario_lp-770_interior_sdc.glb`
- `models/fictional_supercar_-_v12_goblin.glb`
- `models/city/apartment_block.glb`
- `models/city/highrise.glb`
- `models/city/corner_shop.glb`

Os prédios vêm do Downtown City MegaKit Standard (CC0). Os dois carros são CC BY 4.0 e permanecem com os créditos em `ASSET_CREDITS.md`.
