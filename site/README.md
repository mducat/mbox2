# Site de Music Box 2 (musicbox2.com)

Des pages statiques : HTML, CSS et JavaScript, sans dépendance. Seul le dossier `public/` est servi.

- `public/index.html` : la page en anglais, ouverte par défaut ; `public/fr/index.html` :
  la même en français. Un texte changé dans l'une est à changer dans l'autre ;
- `public/style.css` : la mise en forme, commune ;
- `public/img/` : les captures finissent par `-en` ou `-fr` quand on y lit du texte ;
- `public/cercle.js` : le cercle d'accords à écouter ;
- `public/releases.js` : la version à télécharger et la liste des changements, lues
  sur GitHub ;
- `public/videos.js` : les vidéos se lancent quand elles sont à l'écran ;
- `wiki/` : les pages du wiki en Markdown, en anglais, et `wiki/fr/` en français ;
  `public/wiki/` et `public/fr/wiki/` : les mêmes en HTML, écrites par `build_wiki.py`.

## Le wiki

[musicbox2.com/wiki](https://musicbox2.com/wiki/) explique chaque onglet, en anglais
et en [français](https://musicbox2.com/fr/wiki/), avec les noms que l'interface donne aux
boutons dans chaque langue (`core/src/i18n/en.cpp` pour l'anglais). Une fonction
ajoutée ou changée dans l'application se décrit là, pas dans le README du dépôt.

1. Modifier la page dans `wiki/` et sa traduction, du même nom, dans `wiki/fr/`. Pour une
   nouvelle page, ajouter aussi son nom dans `GROUPS`, au début de `build_wiki.py`.
2. Réécrire les pages HTML, et les commiter avec le reste :

   ```
   pip install markdown==3.11.5
   python site/build_wiki.py --translated chords
   ```

   `--translated` dit que la page française `chords.md` est à jour avec l'anglaise. Sans
   page anglaise modifiée, `python site/build_wiki.py` suffit.

Chaque page française garde l'empreinte de la page anglaise dont elle vient : si l'anglaise
change seule, le script échoue et nomme la page en retard. Il échoue aussi sur un lien ou
une image introuvable. Le workflow GitHub « Site »
vérifie que les pages HTML sont à jour.

## Les releases s'affichent toutes seules

La page demande au navigateur du visiteur les releases publiées de `mducat/mbox2`.
Publier avec `tools/release.ps1 -Publish` suffit : le bouton de téléchargement, le
numéro de version, la date et « Ce qui a changé » suivent, au plus tard dix minutes
après chez un visiteur déjà venu.

- Les notes s'affichent telles qu'elles sont écrites sur GitHub, dans les deux langues
  du site.
- Les brouillons et les pré-versions ne sont pas montrés.
- Le bouton pointe vers le premier fichier `…Windows….zip` de la release.
- « Ce qui a changé » reprend les lignes à puces des notes, les six premières de
  chaque version. Pour un texte plus lisible que les titres de PR, modifie les notes
  de la release sur GitHub.
- Si GitHub ne répond pas, les boutons mènent à la page des releases.

## Voir le site sur son PC

```
python -m http.server 8000 --directory site/public
```

puis ouvrir <http://localhost:8000>.

## Installer sur le serveur, derrière Nginx Proxy Manager

Le site tourne dans un petit conteneur nginx (`docker-compose.yml`), sans port ouvert
sur le serveur. Nginx Proxy Manager (NPM) le joint par le réseau Docker et s'occupe du
HTTPS.

1. **Domaine.** Chez le vendeur du domaine, faire pointer `musicbox2.com` et
   `www.musicbox2.com` vers le serveur (enregistrement A pour l'IPv4, AAAA pour l'IPv6).

2. **Récupérer le site**, seulement son dossier :

   ```
   sudo git clone --depth 1 --filter=blob:none --sparse https://github.com/mducat/mbox2.git /opt/mbox2
   sudo git -C /opt/mbox2 sparse-checkout set site
   cd /opt/mbox2/site
   ```

3. **Trouver le réseau de NPM.** Repérer le nom de son conteneur avec `docker ps`, puis :

   ```
   docker inspect -f '{{range $k, $v := .NetworkSettings.Networks}}{{println $k}}{{end}}' NOM_DU_CONTENEUR
   ```

   La réponse ressemble à `npm_default`. L'écrire dans `.env` et lancer le site :

   ```
   echo "NPM_NETWORK=npm_default" | sudo tee .env
   sudo docker compose up -d
   ```

4. **Dans NPM**, *Hosts → Proxy Hosts → Add Proxy Host* :

   | Onglet | Champ | Valeur |
   |---|---|---|
   | Details | Domain Names | `musicbox2.com` et `www.musicbox2.com` |
   | Details | Scheme | `http` |
   | Details | Forward Hostname / IP | `mbox2-site` |
   | Details | Forward Port | `80` |
   | Details | Cache Assets | désactivé, sinon une mise à jour du site tarde à se voir |
   | Details | Block Common Exploits | activé |
   | SSL | SSL Certificate | *Request a new SSL Certificate* |
   | SSL | Force SSL, HTTP/2 Support | activés |

   Le certificat ne s'obtient qu'une fois le domaine arrivé sur le serveur (étape 1),
   avec les ports 80 et 443 ouverts. `www` est renvoyé vers `musicbox2.com` par le site.

5. **Mises à jour du site.** Pour que le serveur prenne aussi les modifications poussées
   sur `main`, une ligne dans `sudo crontab -e` :

   ```
   */10 * * * * git -C /opt/mbox2 pull --quiet --ff-only
   ```

   La page change sans redémarrer. Seule une modification de `nginx.conf` demande
   `sudo docker compose restart`. Les releases n'ont besoin de rien.

Si NPM répond *502 Bad Gateway*, le conteneur n'est pas sur son réseau : vérifier
`NPM_NETWORK`. Si NPM est sur une autre machine, ou n'est pas dans Docker, remplacer
dans `docker-compose.yml` les deux parties `networks` par `ports: ["8080:80"]`, et
mettre dans NPM l'adresse IP du serveur et le port `8080`.

## Polices

Gabarito et Figtree, sous licence SIL Open Font License (`public/fonts/`), servies par
le site : aucune requête ne part vers Google.
