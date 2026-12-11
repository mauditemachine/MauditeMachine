# Signature et notarisation Apple des installeurs Mac (MM-RYTM, MM-ARP)

2026-12-06, Mika : "ca ne fonctionne pas avec le fichier downloade ! je veux que ca fonctionne !".
Un .pkg telecharge par un navigateur n'ouvre sans alerte que s'il est signe "Developer ID" et notarise par Apple.
Le workflow `Plugin public` (`.github/workflows/plugin-public.yml`) le fait des que les cinq secrets ci-dessous existent ;
sans eux, il publie comme avant (non signe).

## 1. Compte

Apple Developer Program, 99 USD par an : https://developer.apple.com/programs/enroll/ (Apple ID avec double
authentification, piece d'identite ; validation en general sous 48 h). En individuel, le nom affiche par macOS est le
nom legal du compte.

## 2. Les deux certificats (sur le Mac, une fois)

1. Xcode > Settings > Accounts > ajouter l'Apple ID > Manage Certificates > `+` :
   **Developer ID Application** puis **Developer ID Installer**.
2. Trousseaux d'acces > Mes certificats : selectionner les deux (avec leur cle privee) > Exporter 2 elements >
   `mm-devid.p12`, avec un mot de passe.
3. `base64 -i mm-devid.p12 | pbcopy`

## 3. Mot de passe d'app pour la notarisation

https://account.apple.com > Connexion et securite > Mots de passe d'app > en creer un ("notarytool").
Team ID : https://developer.apple.com/account > Membership details (10 caracteres).

## 4. Secrets du depot

GitHub > mauditemachine/MauditeMachine > Settings > Secrets and variables > Actions > New repository secret :

| Secret | Valeur |
| --- | --- |
| `MAC_CERTS_P12` | le texte base64 de l'etape 2.3 |
| `MAC_CERTS_PASSWORD` | le mot de passe du .p12 |
| `APPLE_ID` | l'adresse de l'Apple ID |
| `APPLE_TEAM_ID` | le Team ID |
| `APPLE_APP_PASSWORD` | le mot de passe d'app |

## 5. Publier

Actions > "Plugin public (MM-RYTM, MM-ARP)" > Run workflow, une fois `rytm`, une fois `arp`. Le job Mac signe le
.vst3 (runtime durci, horodatage), signe le .pkg, le soumet a Apple (`notarytool --wait`), agrafe le ticket
(`stapler`) et verifie avec `spctl --assess --type install`. Le .pkg telecharge s'ouvre alors au double-clic.
La ligne Terminal de `/download/` (`public/install/mac.sh`) continue de marcher.
