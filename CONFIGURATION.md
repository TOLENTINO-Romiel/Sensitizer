# Existing server configuration

The Complete release depends on the existing Sensitizer base web application. Its original configuration and login implementation were not supplied with this archive. Do not treat the example below as a replacement for the original application.

| Setting | Expected value or requirement |
| --- | --- |
| Web root | `C:\xampp\sensitizer-local` (installer default) |
| Private directory | `C:\xampp\sensitizer-private` (outside web root) |
| PHP executable | `C:\SensitizerServer\php\php.exe` |
| Database | Existing `sensitizer` database |
| Application account | Existing `sensitizer_app` at localhost (as used by supplied SQL grants) |
| Device key | `complete-device-key.txt` in private directory, 64 lowercase hexadecimal characters |
| API endpoint | HTTPS URL matching the deployed `api/complete.php?device=1` |

The existing `config.php` must supply `PRIVATE_DIR`, `db()`, `browser_session()`, `csrf_token()`, `csrf_valid()`, `json_out()` and `no_cache()`, together with the other existing application authentication and configuration behavior. The dashboard expects `login.php` and a valid `$_SESSION['ok']` session. Preserve the base application's security controls.

`deployment.example.ini` is a documentation-only template; neither the installer nor firmware reads it. Do not copy it into the public web root with real values. Configure the real server through its existing private settings.
