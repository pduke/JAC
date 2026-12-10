# JAC — Client applications and communications security

JAC 1.0 is a free, open-source graphical interface system for applications ranging from small AVR microcontrollers to Linux computers. A client constructs and manages its interface at runtime using JSON messages; JAC supplies native graphical controls and returns operator actions. A client need not be headless and can use JAC as a supplementary interface. JAC is not a web application framework.

Official native AVR C, Arduino C/C++ and Linux C client libraries are available in the source tree. No library is mandatory for applications implementing the protocol directly. Serial is implemented in the Linux console, including manually established Bluetooth RFCOMM. TCP/IP and managed transport recovery have been tested on the Pi Zero, including hardware UART, USB gadget serial and manual RFCOMM. Native Bluetooth management is planned.

## Security and communications

JAC does not provide built-in encryption, peer authentication, message integrity protection or access control. Its JSON messages are plaintext at the protocol layer. Password masking and routine diagnostic redaction are privacy features, not security mechanisms. Passwords and other sensitive values remain visible to anyone able to monitor unprotected traffic. Rejected requests can also appear unredacted in displayed or saved error logs (see Section 8.2).

Direct USB serial connections can reduce exposure by requiring access to the equipment. Bluetooth can support proximity-based operation, but range is not a security boundary; use appropriate pairing and encryption where supported. TCP/IP connections should be restricted to trusted networks or protected using established mechanisms such as VPNs or SSH tunnels. Do not expose an unprotected JAC endpoint directly to the public Internet. The initial TCP listener binds all IPv4 interfaces and accepts one connection without authentication; restrict access at the network or host firewall.

Authentication, authorization, validation of operator commands and operational safety are the responsibility of the client application and deployment. JAC is not a security boundary or a safety-critical control system. The protocol intentionally leaves communications protection to the transport and deployment rather than imposing cryptographic overhead on resource-constrained clients.

See [JAC Protocol](../protocol/JAC-Protocol.md), especially Sections 8.2 and 8.4, for the diagnostic logging policy and protocol-level limitations.
