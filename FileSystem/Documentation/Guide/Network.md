# Setting up the network

TediOS uses the first [network card](../Kernel/Networking.md#cards) that it finds. Without changes, the router gives it an address with DHCP.
`ipconfig` displays what it has.

`C:\System\Network.yaml` is for another address, or other DNS servers:

```yaml
dhcp: false
address: 192.168.1.50
mask: 255.255.255.0
gateway: 192.168.1.1
dns: [192.168.1.1, 1.1.1.1]
```

| Name | What it is |
|---|---|
| `dhcp` | `true`: the router gives the address, the mask and the gateway, and those in the file are not used. `false`: the file does. Without this line, it is `false` when there is an `address` |
| `address` | The address of this system. Take one that the router does not give to others |
| `mask` | The subnet mask, `255.255.255.0` if it is not there |
| `gateway` | The router. Without it, only systems in the same network can be reached |
| `dns` | The DNS servers, 3 at most. The next one is asked when the one before it does not answer. With DHCP, they replace those of the router |

The servers can be in one line as above, or each in a line of its own that starts with `-`.

The kernel reads the file before it uses the network, so with a fixed address it never asks DHCP. After changing the file, this uses it at once:

```
ipconfig /reload
```

When something in the file is wrong, like a gateway in another network, TediOS starts with DHCP. The start screen and `ipconfig` display the line and what is
wrong with it, and `ipconfig /reload` then changes nothing.

`ipconfig /static` and `ipconfig /renew` do not change the file: what they do lasts until TediOS starts again. `install` does not replace the file.
