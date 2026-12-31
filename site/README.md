# Site de Music Box 2 (musicbox2.com)

Une page statique : HTML, CSS et JavaScript, sans dépendance ni étape de
compilation. Seul le dossier `public/` est servi.

- `public/index.html`, `public/style.css` : la page ;
- `public/cercle.js` : le cercle d'accords à écouter ;
- `public/releases.js` : la version à télécharger et la liste des changements, lues
  sur GitHub ;
- `public/videos.js` : les vidéos se lancent quand elles sont à l'écran.

## Les releases s'affichent toutes seules

La page demande au navigateur du visiteur les releases publiées de `mducat/mbox2`.
Publier avec `tools/release.ps1 -Publish` suffit : le bouton de téléchargement, le
numéro de version, la date et « Ce qui a changé » suivent, au plus tard dix minutes
après chez un visiteur déjà venu.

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

## Installer sur un serveur (Debian / Ubuntu, nginx)

1. Chez le vendeur du domaine, faire pointer `musicbox2.com` et `www.musicbox2.com`
   vers le serveur (enregistrement A pour l'IPv4, AAAA pour l'IPv6).
2. Récupérer seulement le dossier du site :

   ```
   sudo apt install nginx git certbot python3-certbot-nginx
   sudo git clone --depth 1 --filter=blob:none --sparse https://github.com/mducat/mbox2.git /var/www/mbox2
   sudo git -C /var/www/mbox2 sparse-checkout set site
   ```

3. Installer la configuration nginx, puis le certificat HTTPS :

   ```
   sudo cp /var/www/mbox2/site/nginx.conf /etc/nginx/sites-available/musicbox2.com
   sudo ln -s /etc/nginx/sites-available/musicbox2.com /etc/nginx/sites-enabled/
   sudo nginx -t && sudo systemctl reload nginx
   sudo certbot --nginx -d musicbox2.com -d www.musicbox2.com
   ```

4. Pour que le serveur prenne aussi les modifications du site poussées sur `main`,
   une ligne dans `sudo crontab -e` :

   ```
   */10 * * * * git -C /var/www/mbox2 pull --quiet --ff-only
   ```

   Les releases n'en ont pas besoin.

## Polices

Gabarito et Figtree, sous licence SIL Open Font License (`public/fonts/`), servies par
le site : aucune requête ne part vers Google.
