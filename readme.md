# esp-dns-sinkhole

A DNS ad blocker that runs on an ESP32. You point a device's DNS at the board. If the name being looked up is on the blocklist, the board answers with a fake address (0.0.0.0). If it isn't, the board asks 1.1.1.1 and passes the real answer back.

I got my hands on an ESP32 and wanted to tinker with it. An ad blocker seemed like a cool starter project and the idea looked simple enough. Holy crap, it took me a decent while.

Your browser's ad blocker already does a decent job, so don't use this because you need it. This project is mostly me getting my ass whooped by C++ and DNS headers.

Quick note on how this got made: I used Claude a lot as a tutor and to review my code. It also wrote the code for the bin file header (writing it on the laptop and reading it on the ESP32), because I got sick of that part. The DNS handling, the forwarding and the Bloom filter are what I typed myself.

## What it does

- Listens on UDP port 53.
- Pulls the domain name out of each question.
- Checks it against a blocklist.
- Blocked: replies right away. A queries get `0.0.0.0`, AAAA queries get `::`, anything else gets an empty answer.
- Not blocked: forwards it to 1.1.1.1 and sends the reply back to whoever asked.

## How it works

What happens to one question:

```mermaid
flowchart TD
    A["Device asks: what is x.ads.example.com?"] --> B["ESP32 reads the name out of the packet"]
    B --> C["Check the name and its parents against the Bloom filter"]
    C -->|"all 7 bits on"| D["Blocked"]
    C -->|"any bit off"| E["Allowed: save the asker in a slot, swap the query ID"]
    D --> F["Fake answer: A gets 0.0.0.0, AAAA gets ::, anything else empty"]
    F --> G["Device gets the fake answer"]
    E --> H["Forward to 1.1.1.1"]
    H --> I["Reply comes back, the slot number says who asked"]
    I --> J["Put the original ID back, free the slot"]
    J --> K["Device gets the real answer"]
```

How the list gets onto the board:

```mermaid
flowchart LR
    L["hosts list"] --> M["clean.txt<br/>one domain per line"]
    M --> N["dns_loader.cpp<br/>flips 7 bits per name"]
    N --> O["bloom.bin<br/>21-byte header + board"]
    O --> P["LittleFS upload<br/>into the ESP32 flash"]
    P --> Q["Boot: check header,<br/>malloc, load into RAM"]
```

**The question.** A DNS question is a row of bytes: a 12-byte header, the name as length-prefixed pieces (`6reddit3com0`), then type and class. I walk through the name and rebuild `reddit.com`, lowercased.

**The fake answer.** This was the part I liked least. To turn a question into an answer you flip bits in the flags, fix the answer count, and add an answer record you write out by hand in hex. I'd never done bit manipulation or written hex before, so it was a pain in the ass. What got me through it was printing real packets in hex, running `nslookup` against the board, and changing one byte at a time to see what broke.

**The blocklist.** A full list doesn't fit in the ESP32's RAM, so I used a Bloom filter. It's a big row of bits, all off. Adding a name flips 7 of them, picked by hashing the name. Checking a name looks at the same 7. If any is off, the name is definitely not on the list. If all are on, it probably is. It never forgets a name that went in, but now and then it says yes to one that didn't (a false positive).

This was the fun part. The logic is simple. I used xxHash with two seeds and combined them as `h1 + i*h2` to get the 7 positions. I wish I'd had time to try other hash functions and compare them.

**Subdomains.** The list has `ads.example.com` but a device might ask for `x.ads.example.com`. So I check the full name, then drop the leftmost piece and check again: `x.ads.example.com`, `ads.example.com`, `example.com`. Never the bare ending like `com`.

**Forwarding.** For an allowed name the board has to ask 1.1.1.1. It keeps 8 slots. Each slot remembers who asked (IP, port, original query ID, time). The query's ID gets swapped for the slot number before it goes out. When the reply comes back, the slot number says who it's for, I put the original ID back and send it on. A slot with no reply after 2 seconds is freed.

**The list file.** A small tool on the laptop (`dns_loader.cpp`) reads the domain list, builds the bit board and writes `bloom.bin`. The file starts with a 21-byte header. The DNS header was at least something I could get my head around, but this one annoyed me a lot. It's there so the ESP32 can check the file before it loads it:

| Bytes    | What                    |
| -------- | ----------------------- |
| 0 to 3   | `BLM1` (magic)          |
| 4        | k, the number of hashes |
| 5 to 8   | board size in bits      |
| 9 to 12  | seed 1                  |
| 13 to 16 | seed 2                  |
| 17 to 20 | how many names went in  |
| 21 on    | the board               |

At boot the board reads the header, checks the magic and the file size, allocates the bits in RAM and loads them from flash (LittleFS). The board is 880,000 bits (110,000 bytes) with k = 7. The ESP32 had about 267 KB of free heap, but the biggest single free block was only about 110 KB, so that's the ceiling.

## Build and flash

You need an ESP32 Dev Module, the Arduino IDE with ESP32 support, and the LittleFS upload plugin (`arduino-littlefs-upload` by earlephilhower). I built the list on the laptop under WSL.

1. Copy `secrets.h.example` to `secrets.h` and put in your Wi-Fi name and password. `secrets.h` is in `.gitignore`.
2. Get a list. I used the StevenBlack hosts file and cleaned it down to bare domains:
   ```
   grep -E '^0\.0\.0\.0 ' hosts.txt | awk '{print tolower($2)}' | grep -vx -e '0.0.0.0' -e 'localhost' -e 'local' -e 'broadcasthost' | sort -u > clean.txt
   ```
3. Build the file with `dns_loader.cpp`, `bloom.cpp`, and `xxhash.c`:
   ```
   g++ -std=c++20 dns_loader.cpp bloom.cpp xxhash.c -o dns_loader
   ./dns_loader
   ```
   `bloom.bin` should be 21 bytes plus the board (110,021 bytes with the default numbers).
4. Put `bloom.bin` in the sketch's `data/` folder. Close the Serial Monitor. Run "Upload LittleFS to Pico/ESP8266/ESP32" from the command palette. The normal Upload button doesn't touch this file.
5. Flash the sketch. It uses a fixed address (`192.168.1.250`). Change the address, gateway and mask in `setup()` for your network.
6. Set a device's DNS to the board's address by hand. Turn off Private DNS on Android and "secure DNS" in the browser, or they skip the board.
7. Check:
   - `nslookup <a name from your list> 192.168.1.250` gives `0.0.0.0`
   - `nslookup google.com 192.168.1.250` gives a real address

## Results

I used adblock.turtlecute.org, which does 130 checks. Malwarebytes and the browser's secure DNS were off.

| List                                               | Blocked   |
| -------------------------------------------------- | --------- |
| A list of scam and phishing domains (my first one) | 9 of 130  |
| StevenBlack hosts                                  | 55 of 130 |

It doesn't do great. A DNS blocker can only block names that are on its list, and mine only fits around 88,000 names, which isn't enough to cover most of what's out there. The test also checks things DNS can't do, like hiding empty ad boxes on a page. Going from 9 to 55 came from swapping the list, with no code change.

On the Bloom filter itself: at about 10 bits per name the theory says roughly 1 in 100 unlisted names get blocked by mistake. I haven't measured the real rate on the board. My first build had 500,000 bits for 87,681 names, which is under 6 bits per name and would be wrong about 9% of the time in theory, so I made the board bigger.

## Limits

- UDP only. If a device falls back to TCP for DNS, it won't work.
- No DNS over HTTPS or TLS. Browsers and phones that use their own encrypted DNS go around it.
- Replies over 480 bytes get cut off.
- 8 questions in flight at once.
- If `bloom.bin` is missing or broken, setup stops before Wi-Fi starts and the device loses DNS completely.
- It doesn't rejoin Wi-Fi by itself if the router restarts.
- Each device has to be pointed at it by hand unless your router lets you set the DHCP DNS.

## If I come back to this

Keep DNS working when the list file is bad, reconnect Wi-Fi on its own, read bigger replies, try other hash functions, and add a second layer that checks an exact fingerprint list in flash so false positives go away and a bigger list fits.

Lists from [StevenBlack/hosts](https://github.com/StevenBlack/hosts). Hash from [xxHash](https://github.com/Cyan4973/xxHash).
