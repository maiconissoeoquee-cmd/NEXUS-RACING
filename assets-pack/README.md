# Pacotes de assets (modelos 3D e icone)

Coloque aqui os pacotes `.zip` (ou `.tar.xz` / `.tar.gz`) gerados para o NEXUS RACING,
por exemplo `nexus-assets-pack.zip`.

Durante o build no GitHub Actions o passo **"Unpack NEXUS asset packs"** extrai tudo na raiz do
repositorio, respeitando o layout interno do pacote:

- `app/src/main/assets/models/...`  -> modelos GLB (carros, soldado, armas, cidade)
- `app/src/main/res/drawable-nodpi/ic_launcher_foreground.png` -> icone do app (carro)

Se nenhum pacote existir, o jogo continua compilando e usa os modelos procedurais de reserva
e um icone padrao.

Limite do upload pelo navegador do GitHub: 25 MB por arquivo. Se precisar de mais, divida em
varios `.zip` (todos sao extraidos).
