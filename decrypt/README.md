# decrypt

decrypt makes a copy of a client that sends and receives plain data, for a
server without encryption.

```
decrypt client.exe [out.exe]
```

Without `out.exe`, it prints the ciphers of the client and where in the file
each one loads a byte of its key:

```
$ decrypt client_2.0.8.exe
0x0002CDDB	login
0x000D876E	Twofish
0x000D87B3	Twofish
0x0002D772	MD5
```

A client mixes its data with the bytes of a key, by XOR. In the copy, these
loads give 0, which leaves the data as it is. For AES, decrypt prints the place
of the call of a library, and the copy goes on without that call.

| Cipher | Data | Clients |
|---|---|---|
| login | sent, and up to 1.25.0 also received. From 1.26.0 on only with the login server | all |
| Blowfish | sent to the game server | 1.26.0 to 2.0.3d |
| Twofish | sent to the game server | from 2.0.0c on, and the Enhanced Client |
| MD5 | received from the game server | from 2.0.4 on, and the Enhanced Client |
| AES | both, once the game server sends packet 0xE3 | Kingdom Reborn and the Enhanced Client |

- decrypt knows the ciphers of every client from 1.23 to 7.0.118.46, of its 3D
  version (`uotd.exe`), of Kingdom Reborn (`UOKR.exe`), and of the Enhanced
  Client (`UOSA.exe`) up to 4.0.118.50. It refuses a client with another cipher.
- The God client sends plain data already, so decrypt says that it has no login
  cipher.
- The copy still sends its seed first, as every client does.
