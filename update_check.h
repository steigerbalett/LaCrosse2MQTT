#ifndef UPDATE_CHECK_H
#define UPDATE_CHECK_H

#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <time.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION_MAJOR >= 4
#include <SHA2Builder.h>        // Arduino ESP32 Core 4 has no mbedtls/sha256.h any more
#define L2M_SHA2BUILDER 1
#else
#include <mbedtls/sha256.h>
#endif

// GitHub Repository Info
#define GITHUB_REPO_OWNER "steigerbalett"
#define GITHUB_REPO_NAME "lacrosse2mqtt"
#define GITHUB_RELEASES_URL "https://api.github.com/repos/" GITHUB_REPO_OWNER "/" GITHUB_REPO_NAME "/releases"
#define GITHUB_API_URL GITHUB_RELEASES_URL "/latest"
// Release files are only loaded from here; the device never takes a URL from the browser
#define GITHUB_DOWNLOAD_PREFIX "https://github.com/" GITHUB_REPO_OWNER "/" GITHUB_REPO_NAME "/releases/download/"

// Root certificates for github.com, api.github.com and the download host of the release files
// (release-assets.githubusercontent.com / objects.githubusercontent.com). Several roots, so a change
// of the certificate authority by GitHub does not break the update. Source: Mozilla CA list.
// DigiCert Global Root CA (until 10.11.2031), DigiCert Global Root G2/G3, USERTrust RSA/ECC,
// Sectigo Public Server Authentication Root R46/E46, ISRG Root X1
const char* github_root_ca = \
"-----BEGIN CERTIFICATE-----\n" \
"MIIDrzCCApegAwIBAgIQCDvgVpBCRrGhdWrJWZHHSjANBgkqhkiG9w0BAQUFADBh\n" \
"MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n" \
"d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBD\n" \
"QTAeFw0wNjExMTAwMDAwMDBaFw0zMTExMTAwMDAwMDBaMGExCzAJBgNVBAYTAlVT\n" \
"MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n" \
"b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IENBMIIBIjANBgkqhkiG\n" \
"9w0BAQEFAAOCAQ8AMIIBCgKCAQEA4jvhEXLeqKTTo1eqUKKPC3eQyaKl7hLOllsB\n" \
"CSDMAZOnTjC3U/dDxGkAV53ijSLdhwZAAIEJzs4bg7/fzTtxRuLWZscFs3YnFo97\n" \
"nh6Vfe63SKMI2tavegw5BmV/Sl0fvBf4q77uKNd0f3p4mVmFaG5cIzJLv07A6Fpt\n" \
"43C/dxC//AH2hdmoRBBYMql1GNXRor5H4idq9Joz+EkIYIvUX7Q6hL+hqkpMfT7P\n" \
"T19sdl6gSzeRntwi5m3OFBqOasv+zbMUZBfHWymeMr/y7vrTC0LUq7dBMtoM1O/4\n" \
"gdW7jVg/tRvoSSiicNoxBN33shbyTApOB6jtSj1etX+jkMOvJwIDAQABo2MwYTAO\n" \
"BgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUA95QNVbR\n" \
"TLtm8KPiGxvDl7I90VUwHwYDVR0jBBgwFoAUA95QNVbRTLtm8KPiGxvDl7I90VUw\n" \
"DQYJKoZIhvcNAQEFBQADggEBAMucN6pIExIK+t1EnE9SsPTfrgT1eXkIoyQY/Esr\n" \
"hMAtudXH/vTBH1jLuG2cenTnmCmrEbXjcKChzUyImZOMkXDiqw8cvpOp/2PV5Adg\n" \
"06O/nVsJ8dWO41P0jmP6P6fbtGbfYmbW0W5BjfIttep3Sp+dWOIrWcBAI+0tKIJF\n" \
"PnlUkiaY4IBIqDfv8NZ5YBberOgOzW6sRBc4L0na4UU+Krk2U886UAb3LujEV0ls\n" \
"YSEY1QSteDwsOoBrp+uvFRTp2InBuThs4pFsiv9kuXclVzDAGySj4dzp30d8tbQk\n" \
"CAUw7C29C79Fv1C5qfPrmAESrciIxpg0X40KPMbp1ZWVbd4=\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh\n" \
"MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n" \
"d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH\n" \
"MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT\n" \
"MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n" \
"b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG\n" \
"9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI\n" \
"2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx\n" \
"1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ\n" \
"q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz\n" \
"tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ\n" \
"vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP\n" \
"BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV\n" \
"5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY\n" \
"1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4\n" \
"NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG\n" \
"Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91\n" \
"8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe\n" \
"pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl\n" \
"MrY=\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIICPzCCAcWgAwIBAgIQBVVWvPJepDU1w6QP1atFcjAKBggqhkjOPQQDAzBhMQsw\n" \
"CQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3d3cu\n" \
"ZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBHMzAe\n" \
"Fw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVTMRUw\n" \
"EwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5jb20x\n" \
"IDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEczMHYwEAYHKoZIzj0CAQYF\n" \
"K4EEACIDYgAE3afZu4q4C/sLfyHS8L6+c/MzXRq8NOrexpu80JX28MzQC7phW1FG\n" \
"fp4tn+6OYwwX7Adw9c+ELkCDnOg/QW07rdOkFFk2eJ0DQ+4QE2xy3q6Ip6FrtUPO\n" \
"Z9wj/wMco+I+o0IwQDAPBgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAd\n" \
"BgNVHQ4EFgQUs9tIpPmhxdiuNkHMEWNpYim8S8YwCgYIKoZIzj0EAwMDaAAwZQIx\n" \
"AK288mw/EkrRLTnDCgmXc/SINoyIJ7vmiI1Qhadj+Z4y3maTD/HMsQmP3Wyr+mt/\n" \
"oAIwOWZbwmSNuJ5Q3KjVSaLtx9zRSX8XAbjIho9OjIgrqJqpisXRAL34VOKa5Vt8\n" \
"sycX\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIIF3jCCA8agAwIBAgIQAf1tMPyjylGoG7xkDjUDLTANBgkqhkiG9w0BAQwFADCB\n" \
"iDELMAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0pl\n" \
"cnNleSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNV\n" \
"BAMTJVVTRVJUcnVzdCBSU0EgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAw\n" \
"MjAxMDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNV\n" \
"BAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVU\n" \
"aGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBSU0EgQ2Vy\n" \
"dGlmaWNhdGlvbiBBdXRob3JpdHkwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK\n" \
"AoICAQCAEmUXNg7D2wiz0KxXDXbtzSfTTK1Qg2HiqiBNCS1kCdzOiZ/MPans9s/B\n" \
"3PHTsdZ7NygRK0faOca8Ohm0X6a9fZ2jY0K2dvKpOyuR+OJv0OwWIJAJPuLodMkY\n" \
"tJHUYmTbf6MG8YgYapAiPLz+E/CHFHv25B+O1ORRxhFnRghRy4YUVD+8M/5+bJz/\n" \
"Fp0YvVGONaanZshyZ9shZrHUm3gDwFA66Mzw3LyeTP6vBZY1H1dat//O+T23LLb2\n" \
"VN3I5xI6Ta5MirdcmrS3ID3KfyI0rn47aGYBROcBTkZTmzNg95S+UzeQc0PzMsNT\n" \
"79uq/nROacdrjGCT3sTHDN/hMq7MkztReJVni+49Vv4M0GkPGw/zJSZrM233bkf6\n" \
"c0Plfg6lZrEpfDKEY1WJxA3Bk1QwGROs0303p+tdOmw1XNtB1xLaqUkL39iAigmT\n" \
"Yo61Zs8liM2EuLE/pDkP2QKe6xJMlXzzawWpXhaDzLhn4ugTncxbgtNMs+1b/97l\n" \
"c6wjOy0AvzVVdAlJ2ElYGn+SNuZRkg7zJn0cTRe8yexDJtC/QV9AqURE9JnnV4ee\n" \
"UB9XVKg+/XRjL7FQZQnmWEIuQxpMtPAlR1n6BB6T1CZGSlCBst6+eLf8ZxXhyVeE\n" \
"Hg9j1uliutZfVS7qXMYoCAQlObgOK6nyTJccBz8NUvXt7y+CDwIDAQABo0IwQDAd\n" \
"BgNVHQ4EFgQUU3m/WqorSs9UgOHYm8Cd8rIDZsswDgYDVR0PAQH/BAQDAgEGMA8G\n" \
"A1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAFzUfA3P9wF9QZllDHPF\n" \
"Up/L+M+ZBn8b2kMVn54CVVeWFPFSPCeHlCjtHzoBN6J2/FNQwISbxmtOuowhT6KO\n" \
"VWKR82kV2LyI48SqC/3vqOlLVSoGIG1VeCkZ7l8wXEskEVX/JJpuXior7gtNn3/3\n" \
"ATiUFJVDBwn7YKnuHKsSjKCaXqeYalltiz8I+8jRRa8YFWSQEg9zKC7F4iRO/Fjs\n" \
"8PRF/iKz6y+O0tlFYQXBl2+odnKPi4w2r78NBc5xjeambx9spnFixdjQg3IM8WcR\n" \
"iQycE0xyNN+81XHfqnHd4blsjDwSXWXavVcStkNr/+XeTWYRUc+ZruwXtuhxkYze\n" \
"Sf7dNXGiFSeUHM9h4ya7b6NnJSFd5t0dCy5oGzuCr+yDZ4XUmFF0sbmZgIn/f3gZ\n" \
"XHlKYC6SQK5MNyosycdiyA5d9zZbyuAlJQG03RoHnHcAP9Dc1ew91Pq7P8yF1m9/\n" \
"qS3fuQL39ZeatTXaw2ewh0qpKJ4jjv9cJ2vhsE/zB+4ALtRZh8tSQZXq9EfX7mRB\n" \
"VXyNWQKV3WKdwrnuWih0hKWbt5DHDAff9Yk2dDLWKMGwsAvgnEzDHNb842m1R0aB\n" \
"L6KCq9NjRHDEjf8tM7qtj3u1cIiuPhnPQCjY/MiQu12ZIvVS5ljFH4gxQ+6IHdfG\n" \
"jjxDah2nGN59PRbxYvnKkKj9\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIICjzCCAhWgAwIBAgIQXIuZxVqUxdJxVt7NiYDMJjAKBggqhkjOPQQDAzCBiDEL\n" \
"MAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNl\n" \
"eSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMT\n" \
"JVVTRVJUcnVzdCBFQ0MgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAwMjAx\n" \
"MDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNVBAgT\n" \
"Ck5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVUaGUg\n" \
"VVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBFQ0MgQ2VydGlm\n" \
"aWNhdGlvbiBBdXRob3JpdHkwdjAQBgcqhkjOPQIBBgUrgQQAIgNiAAQarFRaqflo\n" \
"I+d61SRvU8Za2EurxtW20eZzca7dnNYMYf3boIkDuAUU7FfO7l0/4iGzzvfUinng\n" \
"o4N+LZfQYcTxmdwlkWOrfzCjtHDix6EznPO/LlxTsV+zfTJ/ijTjeXmjQjBAMB0G\n" \
"A1UdDgQWBBQ64QmG1M8ZwpZ2dEl23OA1xmNjmjAOBgNVHQ8BAf8EBAMCAQYwDwYD\n" \
"VR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAwNoADBlAjA2Z6EWCNzklwBBHU6+4WMB\n" \
"zzuqQhFkoJ2UOQIReVx7Hfpkue4WQrO/isIJxOzksU0CMQDpKmFHjFJKS04YcPbW\n" \
"RNZu9YO6bVi9JNlWSOrvxKJGgYhqOkbRqZtNyWHa0V1Xahg=\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIIFijCCA3KgAwIBAgIQdY39i658BwD6qSWn4cetFDANBgkqhkiG9w0BAQwFADBf\n" \
"MQswCQYDVQQGEwJHQjEYMBYGA1UEChMPU2VjdGlnbyBMaW1pdGVkMTYwNAYDVQQD\n" \
"Ey1TZWN0aWdvIFB1YmxpYyBTZXJ2ZXIgQXV0aGVudGljYXRpb24gUm9vdCBSNDYw\n" \
"HhcNMjEwMzIyMDAwMDAwWhcNNDYwMzIxMjM1OTU5WjBfMQswCQYDVQQGEwJHQjEY\n" \
"MBYGA1UEChMPU2VjdGlnbyBMaW1pdGVkMTYwNAYDVQQDEy1TZWN0aWdvIFB1Ymxp\n" \
"YyBTZXJ2ZXIgQXV0aGVudGljYXRpb24gUm9vdCBSNDYwggIiMA0GCSqGSIb3DQEB\n" \
"AQUAA4ICDwAwggIKAoICAQCTvtU2UnXYASOgHEdCSe5jtrch/cSV1UgrJnwUUxDa\n" \
"ef0rty2k1Cz66jLdScK5vQ9IPXtamFSvnl0xdE8H/FAh3aTPaE8bEmNtJZlMKpnz\n" \
"SDBh+oF8HqcIStw+KxwfGExxqjWMrfhu6DtK2eWUAtaJhBOqbchPM8xQljeSM9xf\n" \
"iOefVNlI8JhD1mb9nxc4Q8UBUQvX4yMPFF1bFOdLvt30yNoDN9HWOaEhUTCDsG3X\n" \
"ME6WW5HwcCSrv0WBZEMNvSE6Lzzpng3LILVCJ8zab5vuZDCQOc2TZYEhMbUjUDM3\n" \
"IuM47fgxMMxF/mL50V0yeUKH32rMVhlATc6qu/m1dkmU8Sf4kaWD5QazYw6A3OAS\n" \
"VYCmO2a0OYctyPDQ0RTp5A1NDvZdV3LFOxxHVp3i1fuBYYzMTYCQNFu31xR13NgE\n" \
"SJ/AwSiItOkcyqex8Va3e0lMWeUgFaiEAin6OJRpmkkGj80feRQXEgyDet4fsZfu\n" \
"+Zd4KKTIRJLpfSYFplhym3kT2BFfrsU4YjRosoYwjviQYZ4ybPUHNs2iTG7sijbt\n" \
"8uaZFURww3y8nDnAtOFr94MlI1fZEoDlSfB1D++N6xybVCi0ITz8fAr/73trdf+L\n" \
"HaAZBav6+CuBQug4urv7qv094PPK306Xlynt8xhW6aWWrL3DkJiy4Pmi1KZHQ3xt\n" \
"zwIDAQABo0IwQDAdBgNVHQ4EFgQUVnNYZJX5khqwEioEYnmhQBWIIUkwDgYDVR0P\n" \
"AQH/BAQDAgGGMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAC9c\n" \
"mTz8Bl6MlC5w6tIyMY208FHVvArzZJ8HXtXBc2hkeqK5Duj5XYUtqDdFqij0lgVQ\n" \
"YKlJfp/imTYpE0RHap1VIDzYm/EDMrraQKFz6oOht0SmDpkBm+S8f74TlH7Kph52\n" \
"gDY9hAaLMyZlbcp+nv4fjFg4exqDsQ+8FxG75gbMY/qB8oFM2gsQa6H61SilzwZA\n" \
"Fv97fRheORKkU55+MkIQpiGRqRxOF3yEvJ+M0ejf5lG5Nkc/kLnHvALcWxxPDkjB\n" \
"JYOcCj+esQMzEhonrPcibCTRAUH4WAP+JWgiH5paPHxsnnVI84HxZmduTILA7rpX\n" \
"DhjvLpr3Etiga+kFpaHpaPi8TD8SHkXoUsCjvxInebnMMTzD9joiFgOgyY9mpFui\n" \
"TdaBJQbpdqQACj7LzTWb4OE4y2BThihCQRxEV+ioratF4yUQvNs+ZUH7G6aXD+u5\n" \
"dHn5HrwdVw1Hr8Mvn4dGp+smWg9WY7ViYG4A++MnESLn/pmPNPW56MORcr3Ywx65\n" \
"LvKRRFHQV80MNNVIIb/bE/FmJUNS0nAiNs2fxBx1IK1jcmMGDw4nztJqDby1ORrp\n" \
"0XZ60Vzk50lJLVU3aPAaOpg+VBeHVOmmJ1CJeyAvP/+/oYtKR5j/K3tJPsMpRmAY\n" \
"QqszKbrAKbkTidOIijlBO8n9pu0f9GBj39ItVQGL\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"MIICOjCCAcGgAwIBAgIQQvLM2htpN0RfFf51KBC49DAKBggqhkjOPQQDAzBfMQsw\n" \
"CQYDVQQGEwJHQjEYMBYGA1UEChMPU2VjdGlnbyBMaW1pdGVkMTYwNAYDVQQDEy1T\n" \
"ZWN0aWdvIFB1YmxpYyBTZXJ2ZXIgQXV0aGVudGljYXRpb24gUm9vdCBFNDYwHhcN\n" \
"MjEwMzIyMDAwMDAwWhcNNDYwMzIxMjM1OTU5WjBfMQswCQYDVQQGEwJHQjEYMBYG\n" \
"A1UEChMPU2VjdGlnbyBMaW1pdGVkMTYwNAYDVQQDEy1TZWN0aWdvIFB1YmxpYyBT\n" \
"ZXJ2ZXIgQXV0aGVudGljYXRpb24gUm9vdCBFNDYwdjAQBgcqhkjOPQIBBgUrgQQA\n" \
"IgNiAAR2+pmpbiDt+dd34wc7qNs9Xzjoq1WmVk/WSOrsfy2qw7LFeeyZYX8QeccC\n" \
"WvkEN/U0NSt3zn8gj1KjAIns1aeibVvjS5KToID1AZTc8GgHHs3u/iVStSBDHBv+\n" \
"6xnOQ6OjQjBAMB0GA1UdDgQWBBTRItpMWfFLXyY4qp3W7usNw/upYTAOBgNVHQ8B\n" \
"Af8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAwNnADBkAjAn7qRa\n" \
"qCG76UeXlImldCBteU/IvZNeWBj7LRoAasm4PdCkT0RHlAFWovgzJQxC36oCMB3q\n" \
"4S6ILuH5px0CMk7yn2xVdOOurvulGu7t0vzCAxHrRVxgED1cf5kDW21USAGKcw==\n" \
"-----END CERTIFICATE-----\n" \
"-----BEGIN CERTIFICATE-----\n" \
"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\n" \
"-----END CERTIFICATE-----\n";

struct UpdateInfo {
    bool available;
    String latestVersion;
    String currentVersion;
    String downloadUrl;
    String releaseNotes;
    String publishedAt;
    int fileSize;
    String errorMessage;
    String sha256;          // "sha256:<hex>" from the GitHub API (asset digest), empty if not given
    bool certBundleFailed;
    bool requiresUserConfirmation;
    bool prerelease;        // the checked release is a beta
    bool selected;          // a release chosen by tag (beta or older version), not "latest"
    int versionComparison;  // installed version compared with the checked one: -1 older, 0 same, 1 newer
};

UpdateInfo updateInfo;
bool updateCheckInProgress = false;
bool updateInstallInProgress = false;
int updateProgress = 0;

// Hilfsfunktion: Prüfe ob NTP synchronisiert ist
bool isNTPSynced() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        return false;
    }
    
    // Prüfe ob das Jahr plausibel ist (zwischen 2020 und 2040)
    int year = timeinfo.tm_year + 1900;
    return (year >= 2020 && year <= 2040);
}

// Hilfsfunktion: Gebe aktuelle Zeit als String zurück
String getCurrentTimeString() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        return "Time not available";
    }
    
    char buffer[64];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
    return String(buffer);
}

// Struktur für geparste Versionsnummer
struct ParsedVersion {
    int major;
    int minor;
    int patch;
    String preRelease;  // z.B. "alpha", "beta", "rc1"
    String build;       // z.B. "build.123"
    bool valid;
};

// Hilfsfunktion: Parse Versionsnummer
ParsedVersion parseVersion(String version) {
    ParsedVersion pv;
    pv.major = 0;
    pv.minor = 0;
    pv.patch = 0;
    pv.preRelease = "";
    pv.build = "";
    pv.valid = false;
    
    // Entferne führende/trailing Whitespaces
    version.trim();
    if (version.isEmpty()) return pv;
    
    // Entferne 'v' oder 'V' Präfix
    if (version.startsWith("v") || version.startsWith("V")) {
        version = version.substring(1);
    }
    
    // Suche nach Pre-Release Info (nach '-')
    int dashPos = version.indexOf('-');
    if (dashPos > 0) {
        pv.preRelease = version.substring(dashPos + 1);
        version = version.substring(0, dashPos);
    }
    
    // Suche nach Build Metadata (nach '+')
    int plusPos = pv.preRelease.isEmpty() ? version.indexOf('+') : pv.preRelease.indexOf('+');
    if (plusPos > 0) {
        if (pv.preRelease.isEmpty()) {
            pv.build = version.substring(plusPos + 1);
            version = version.substring(0, plusPos);
        } else {
            pv.build = pv.preRelease.substring(plusPos + 1);
            pv.preRelease = pv.preRelease.substring(0, plusPos);
        }
    }
    
    // Parse Major.Minor.Patch
    int firstDot = version.indexOf('.');
    if (firstDot > 0) {
        pv.major = version.substring(0, firstDot).toInt();
        
        int secondDot = version.indexOf('.', firstDot + 1);
        if (secondDot > 0) {
            pv.minor = version.substring(firstDot + 1, secondDot).toInt();
            pv.patch = version.substring(secondDot + 1).toInt();
        } else {
            pv.minor = version.substring(firstDot + 1).toInt();
            pv.patch = 0;
        }
        pv.valid = true;
    } else {
        // Keine Punkte gefunden, versuche als einzelne Zahl
        pv.major = version.toInt();
        pv.valid = (pv.major > 0 || version == "0");
    }
    
    return pv;
}

// Hilfsfunktion: Vergleiche Pre-Release Strings
// Rückgabe: -1 wenn pr1 < pr2, 0 wenn gleich, 1 wenn pr1 > pr2
int comparePreRelease(String pr1, String pr2) {
    // Leerer String = Release-Version (höher als Pre-Release)
    if (pr1.isEmpty() && pr2.isEmpty()) return 0;
    if (pr1.isEmpty()) return 1;   // v1 ist Release, v2 ist Pre-Release
    if (pr2.isEmpty()) return -1;  // v1 ist Pre-Release, v2 ist Release
    
    // Bekannte Pre-Release Typen (in aufsteigender Reihenfolge)
    const String types[] = {"dev", "alpha", "beta", "rc", "release"};
    const int numTypes = 5;
    
    int type1 = -1, type2 = -1;
    int num1 = 0, num2 = 0;
    
    // Parse Pre-Release String (z.B. "beta.3" oder "rc1")
    for (int i = 0; i < numTypes; i++) {
        if (pr1.startsWith(types[i])) {
            type1 = i;
            String remaining = pr1.substring(types[i].length());
            if (remaining.startsWith(".")) remaining = remaining.substring(1);
            num1 = remaining.toInt();
            break;
        }
    }
    
    for (int i = 0; i < numTypes; i++) {
        if (pr2.startsWith(types[i])) {
            type2 = i;
            String remaining = pr2.substring(types[i].length());
            if (remaining.startsWith(".")) remaining = remaining.substring(1);
            num2 = remaining.toInt();
            break;
        }
    }
    
    // Wenn Typen erkannt wurden, vergleiche sie
    if (type1 >= 0 && type2 >= 0) {
        if (type1 < type2) return -1;
        if (type1 > type2) return 1;
        // Gleicher Typ, vergleiche Nummern
        if (num1 < num2) return -1;
        if (num1 > num2) return 1;
        return 0;
    }
    
    // Kurzformen der Tags: a1 = alpha 1, b2 = beta 2 (z.B. v2026.12.4-b2)
    if (type1 < 0 && pr1.length() > 1 && (pr1[0] == 'a' || pr1[0] == 'b') && isDigit(pr1[1])) {
        type1 = (pr1[0] == 'a') ? 1 : 2;
        num1 = pr1.substring(1).toInt();
    }
    if (type2 < 0 && pr2.length() > 1 && (pr2[0] == 'a' || pr2[0] == 'b') && isDigit(pr2[1])) {
        type2 = (pr2[0] == 'a') ? 1 : 2;
        num2 = pr2.substring(1).toInt();
    }
    if (type1 >= 0 && type2 >= 0) {
        if (type1 != type2) return (type1 < type2) ? -1 : 1;
        if (num1 != num2) return (num1 < num2) ? -1 : 1;
        return 0;
    }

    // Fallback: Lexikographischer Vergleich
    if (pr1 < pr2) return -1;
    if (pr1 > pr2) return 1;
    return 0;
}

// Hilfsfunktion: Vergleiche zwei Versionsnummern
// Rückgabe: -1 wenn v1 < v2, 0 wenn gleich, 1 wenn v1 > v2
int compareVersions(String v1, String v2) {
    ParsedVersion pv1 = parseVersion(v1);
    ParsedVersion pv2 = parseVersion(v2);
    
    // Prüfe ob beide Versionen gültig sind
    if (!pv1.valid && !pv2.valid) return 0;
    if (!pv1.valid) return -1;
    if (!pv2.valid) return 1;
    
    // Vergleiche Major
    if (pv1.major < pv2.major) return -1;
    if (pv1.major > pv2.major) return 1;
    
    // Major gleich, vergleiche Minor
    if (pv1.minor < pv2.minor) return -1;
    if (pv1.minor > pv2.minor) return 1;
    
    // Minor gleich, vergleiche Patch
    if (pv1.patch < pv2.patch) return -1;
    if (pv1.patch > pv2.patch) return 1;
    
    // Patch gleich, vergleiche Pre-Release
    int preReleaseComp = comparePreRelease(pv1.preRelease, pv2.preRelease);
    if (preReleaseComp != 0) return preReleaseComp;
    
    // Alles gleich (Build Metadata wird bei Semantic Versioning ignoriert)
    return 0;
}

// A release tag as the web page may send it: v<digits/letters . - _>, at most 40 characters.
// Only the tag is accepted, never a URL; the API and download URLs are built here.
bool isValidReleaseTag(const String &tag) {
    if (tag.length() < 2 || tag.length() > 40 || tag[0] != 'v')
        return false;
    for (unsigned int i = 1; i < tag.length(); i++) {
        char c = tag[i];
        if (!isAlphaNumeric(c) && c != '.' && c != '-' && c != '_')
            return false;
    }
    return true;
}

// The download URL GitHub states must point to a release file of this repository and tag
// (GitHub writes the repository name in its own case, so compared without case).
bool isOwnReleaseDownload(const String &url, const String &tag) {
    String expected = String(GITHUB_DOWNLOAD_PREFIX) + tag + "/";
    String u = url;
    String e = expected;
    u.toLowerCase();
    e.toLowerCase();
    return u.startsWith(e) && url.indexOf("..") < 0 && url.indexOf('?') < 0;
}

// Funktion: Prüfe auf neue Version
// tag empty: the newest full release (releases/latest, no betas).
// tag given: exactly this release (also a beta or an older version), chosen on the update page.
bool checkForUpdate(const String &tag = "") {
    Serial.println("\n========== UPDATE CHECK START ==========");
    
    // WiFi Check
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected");
        updateInfo.errorMessage = "WiFi not connected";
        return false;
    }
    Serial.println("WiFi connected");
    Serial.println("SSID: " + WiFi.SSID());
    Serial.println("IP: " + WiFi.localIP().toString());
    Serial.println("RSSI: " + String(WiFi.RSSI()) + " dBm");
    
    // Memory Check
    uint32_t freeHeap = ESP.getFreeHeap();
    Serial.println("Free heap: " + String(freeHeap) + " bytes");
    if (freeHeap < 40000) {
        Serial.println("ERROR: Insufficient memory for HTTPS (need ~40KB)");
        updateInfo.errorMessage = "Insufficient memory: " + String(freeHeap) + " bytes";
        return false;
    }
    
    // DNS Check
    Serial.println("Resolving api.github.com...");
    IPAddress githubIP;
    if (!WiFi.hostByName("api.github.com", githubIP)) {
        Serial.println("ERROR: DNS resolution failed");
        updateInfo.errorMessage = "DNS resolution failed";
        return false;
    }
    Serial.println("DNS resolved to: " + githubIP.toString());
    
    // NTP Check
    // without the time the validity of the certificate cannot be checked: no update then
    bool ntpOk = isNTPSynced();
    if (!ntpOk) {
        Serial.println("ERROR: System time not synchronized, certificate cannot be checked");
        updateInfo.errorMessage = "System time not synchronized (NTP), try again later";
        return false;
    } else {
        Serial.println("System time synchronized: " + getCurrentTimeString());
    }
    
    updateCheckInProgress = true;
    updateInfo.errorMessage = "";
    updateInfo.certBundleFailed = false;
    updateInfo.requiresUserConfirmation = false;
    updateInfo.available = false;
    updateInfo.prerelease = false;
    updateInfo.selected = tag.length() > 0;
    updateInfo.versionComparison = 0;
    updateInfo.downloadUrl = "";
    updateInfo.sha256 = "";

    if (updateInfo.selected && !isValidReleaseTag(tag)) {
        updateInfo.errorMessage = "Invalid release tag";
        updateCheckInProgress = false;
        return false;
    }
    String apiUrl = updateInfo.selected ? String(GITHUB_RELEASES_URL) + "/tags/" + tag : String(GITHUB_API_URL);
    
    // Stack-Variable statt Heap-Allokation
    WiFiClientSecure client;
    
    client.setCACert(github_root_ca);
    Serial.println("Using certificate validation");
    
    HTTPClient http;
    http.setConnectTimeout(15000);
    http.setTimeout(15000);
    http.setReuse(false);
    
    Serial.println("\nConnecting to GitHub API...");
    Serial.println("URL: " + apiUrl);
    
    if (!http.begin(client, apiUrl)) {
        Serial.println("ERROR: http.begin() failed");
        updateInfo.errorMessage = "Failed to initialize HTTP client";
        updateCheckInProgress = false;
        return false;
    }
    
    http.addHeader("Accept", "application/vnd.github+json");
    http.addHeader("User-Agent", "ESP32-LaCrosse2MQTT");
    
    Serial.println("Sending GET request...");
    Serial.println("Free heap before request: " + String(ESP.getFreeHeap()));
    
    int httpCode = http.GET();
    
    Serial.println("HTTP Response Code: " + String(httpCode));
    Serial.println("Free heap after request: " + String(ESP.getFreeHeap()));
    
    if (httpCode < 0) {
        Serial.println("ERROR: Connection failed!");
        Serial.println("Error: " + http.errorToString(httpCode));
        
        // no retry without certificate check: that would accept any server
        updateInfo.errorMessage = "Connection failed (certificate or network): " + http.errorToString(httpCode);
        http.end();
        updateCheckInProgress = false;
        Serial.println("========== UPDATE CHECK END ==========\n");
        return false;
    }
    
    if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        Serial.println("Response received (" + String(payload.length()) + " bytes)");
        Serial.println("Parsing JSON...");
        
        // only the fields used here: the release notes and the asset list (uploader, URLs of
        // every file ...) would otherwise take several KB of heap
        JsonDocument filter;
        filter["tag_name"] = true;
        filter["body"] = true;
        filter["published_at"] = true;
        filter["prerelease"] = true;
        filter["assets"][0]["name"] = true;
        filter["assets"][0]["browser_download_url"] = true;
        filter["assets"][0]["size"] = true;
        filter["assets"][0]["digest"] = true;

        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload, DeserializationOption::Filter(filter));
        payload = String();
        
        if (!error) {
            updateInfo.latestVersion = doc["tag_name"].as<String>();
            updateInfo.releaseNotes = doc["body"].as<String>();
            updateInfo.publishedAt = doc["published_at"].as<String>();
            updateInfo.prerelease = doc["prerelease"] | false;
            updateInfo.currentVersion = String(LACROSSE2MQTT_VERSION);
            
            Serial.println("JSON parsed successfully");
            Serial.println("Current version: " + updateInfo.currentVersion);
            Serial.println("Latest version:  " + updateInfo.latestVersion);
            
            // Suche nach .bin Asset
            JsonArray assets = doc["assets"];
            for (JsonObject asset : assets) {
                String name = asset["name"].as<String>();
                String url = asset["browser_download_url"].as<String>();
                if (name.endsWith(".bin")) {
                    if (!isOwnReleaseDownload(url, updateInfo.latestVersion)) {
                        Serial.println("Ignoring firmware file outside this repository: " + url);
                        continue;
                    }
                    updateInfo.downloadUrl = url;
                    updateInfo.fileSize = asset["size"].as<int>();
                    updateInfo.sha256 = asset["digest"] | "";
                    Serial.println("Firmware file: " + name);
                    Serial.println("Size: " + String(updateInfo.fileSize) + " bytes");
                    Serial.println("URL: " + updateInfo.downloadUrl);
                    break;
                }
            }
            
            // Vergleiche Versionen
            int versionComparison = compareVersions(updateInfo.currentVersion, updateInfo.latestVersion);
            updateInfo.versionComparison = versionComparison;
            
            if (updateInfo.selected && updateInfo.latestVersion != tag) {
                updateInfo.available = false;
                updateInfo.errorMessage = "GitHub answered with another release";
            } else if (versionComparison == 0) {
                // Versionen sind gleich
                updateInfo.available = false;
                updateInfo.errorMessage = "No update available";
                Serial.println("\nSoftware is up to date");
            } else if (!updateInfo.downloadUrl.isEmpty()) {
                if (updateInfo.selected) {
                    // chosen on the update page: a beta, a newer or an older release; the page asks before a downgrade
                    updateInfo.available = true;
                    Serial.println("\nSelected release " + updateInfo.latestVersion +
                                   (versionComparison > 0 ? " (older than installed)" : ""));
                } else if (versionComparison > 0) {
                    // Aktuelle Version ist neuer als Release-Version
                    updateInfo.available = false;
                    updateInfo.errorMessage = "WARNING: Installed version is newer than latest release";
                    Serial.println("\n⚠️  WARNING: Version Mismatch Detected!");
                    Serial.println("Current version:  " + updateInfo.currentVersion);
                    Serial.println("Latest release:   " + updateInfo.latestVersion);
                    Serial.println("This might indicate a development or pre-release version");
                } else {
                    // Update verfügbar (aktuelle Version ist älter)
                    updateInfo.available = true;
                    Serial.println("\n✓ UPDATE AVAILABLE!");
                    Serial.println("Current version:  " + updateInfo.currentVersion);
                    Serial.println("Latest release:   " + updateInfo.latestVersion);
                }
            } else {
                updateInfo.available = false;
                updateInfo.errorMessage = "No .bin file found in release";
                Serial.println("\nNo .bin file found in latest release");
            }
            
            http.end();
            updateCheckInProgress = false;
            Serial.println("========== UPDATE CHECK END ==========\n");
            return true;
        } else {
            Serial.println("JSON parse error: " + String(error.c_str()));
            updateInfo.errorMessage = "JSON parse error";
        }
    } else if (httpCode == 403) {
        Serial.println("GitHub API rate limit exceeded");
        updateInfo.errorMessage = "Rate limit exceeded. Try again later.";
    } else if (httpCode == 404) {
        Serial.println("Repository or release not found");
        updateInfo.errorMessage = "Repository not found";
    } else {
        Serial.println("HTTP Error: " + String(httpCode));
        updateInfo.errorMessage = "HTTP Error: " + String(httpCode);
    }
    
    http.end();
    updateCheckInProgress = false;
    Serial.println("========== UPDATE CHECK END ==========\n");
    return false;
}

// Funktion: Installiere Update
bool installUpdate() {
    if (updateInfo.downloadUrl.isEmpty()) {
        Serial.println("No download URL available");
        return false;
    }
    
    Serial.println("\n========== FIRMWARE UPDATE START ==========");
    Serial.println("Downloading from: " + updateInfo.downloadUrl);
    Serial.println("Expected size: " + String(updateInfo.fileSize) + " bytes");
    
    updateInstallInProgress = true;
    updateProgress = 0;
    
    // Memory Check
    uint32_t freeHeap = ESP.getFreeHeap();
    Serial.println("Free heap: " + String(freeHeap) + " bytes");
    if (freeHeap < 40000) {
        Serial.println("ERROR: Insufficient memory for download");
        updateInstallInProgress = false;
        return false;
    }
    
    // Stack-Variable statt Heap-Allokation
    WiFiClientSecure client;
    
    // certificate check also for the download: the redirect to the GitHub download host is covered by the roots above
    if (!isNTPSynced()) {
        Serial.println("ERROR: System time not synchronized, certificate cannot be checked");
        updateInstallInProgress = false;
        return false;
    }
    client.setCACert(github_root_ca);
    Serial.println("Using certificate validation for firmware download");
    
    HTTPClient http;
    http.setConnectTimeout(15000);
    http.setTimeout(60000);
    http.setReuse(false);
    
    if (!http.begin(client, updateInfo.downloadUrl)) {
        Serial.println("ERROR: Failed to initialize download");
        updateInstallInProgress = false;
        return false;
    }
    
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    
    Serial.println("Starting download...");
    int httpCode = http.GET();
    
    Serial.println("Download HTTP Code: " + String(httpCode));
    
    if (httpCode < 0) {
        Serial.println("ERROR: Download connection failed!");
        Serial.println("Error: " + http.errorToString(httpCode));
        http.end();
        updateInstallInProgress = false;
        return false;
    }
    
    if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
        int contentLength = http.getSize();
        Serial.println("Download started");
        Serial.println("Content-Length: " + String(contentLength) + " bytes");
        
        if (contentLength > 0) {
            bool canBegin = Update.begin(contentLength);
            
            if (canBegin) {
                WiFiClient *stream = http.getStreamPtr();
                size_t written = 0;
                // SHA-256 of the download, compared with the digest GitHub states for the release file
#ifdef L2M_SHA2BUILDER
                SHA256Builder sha;
                sha.begin();
#else
                mbedtls_sha256_context sha;
                mbedtls_sha256_init(&sha);
                mbedtls_sha256_starts(&sha, 0);
#endif
                uint8_t buff[512] = { 0 };
                
                Serial.println("Writing firmware...");
                unsigned long lastPrint = 0;
                
                while (http.connected() && (written < contentLength)) {
                    size_t available = stream->available();
                    
                    if (available) {
                        int c = stream->readBytes(buff, ((available > sizeof(buff)) ? sizeof(buff) : available));
#ifdef L2M_SHA2BUILDER
                        sha.add(buff, c);
#else
                        mbedtls_sha256_update(&sha, buff, c);
#endif
                        written += Update.write(buff, c);
                        updateProgress = (written * 100) / contentLength;
                        
                        // Zeige Fortschritt alle 5%
                        if (updateProgress >= lastPrint + 5) {
                            Serial.printf("Progress: %d%% (%d / %d bytes)\n", 
                                        updateProgress, written, contentLength);
                            lastPrint = updateProgress;
                        }
                    }
                    delay(1);
                }
                
                Serial.println("Progress: 100% (" + String(written) + " / " + String(contentLength) + " bytes)");

                uint8_t digest[32];
#ifdef L2M_SHA2BUILDER
                sha.calculate();
                sha.getBytes(digest);
#else
                mbedtls_sha256_finish(&sha, digest);
                mbedtls_sha256_free(&sha);
#endif
                char hex[65];
                for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", digest[i]);
                String got = String("sha256:") + hex;
                Serial.println("Download " + got);
                if (updateInfo.sha256.length() > 0 && !updateInfo.sha256.equalsIgnoreCase(got)) {
                    Serial.println("ERROR: SHA-256 does not match the release (" + updateInfo.sha256 + "), update discarded");
                    Update.abort();
                    http.end();
                    updateInstallInProgress = false;
                    Serial.println("========== FIRMWARE UPDATE FAILED ==========\n");
                    return false;
                }

                if (Update.end()) {
                    Serial.println("Firmware written successfully!");
                    
                    if (Update.isFinished()) {
                        Serial.println("Update completed successfully!");
                        Serial.println("\n========== REBOOTING IN 3 SECONDS ==========\n");
                        
                        http.end();
                        updateInstallInProgress = false;
                        
                        delay(3000);
                        ESP.restart();
                        return true;
                    } else {
                        Serial.println("Update not finished properly");
                    }
                } else {
                    Serial.println("Update Error: " + String(Update.getError()));
                    Serial.print("Error details: ");
                    Update.printError(Serial);
                }
            } else {
                Serial.println("Not enough space for update");
                Serial.println("Required: " + String(contentLength) + " bytes");
                Serial.println("Available: " + String(ESP.getFreeSketchSpace()) + " bytes");
            }
        } else {
            Serial.println("Invalid content length");
        }
    } else if (httpCode == 404) {
        Serial.println("Firmware file not found (404)");
    } else {
        Serial.println("HTTP Error: " + String(httpCode));
    }
    
    http.end();
    updateInstallInProgress = false;
    Serial.println("========== FIRMWARE UPDATE FAILED ==========\n");
    return false;
}

#endif