"""RP6502 host bus model: 64 KiB SRAM plus the RIA register window.

The model captures the electrical truth the firmware must respect: the RIA
owns the top 32 bytes of the 65C02 address space, including the CPU's NMI,
RESET and IRQ vectors at $FFFA-$FFFF. SRAM backs only $0000-$FEFF. The
reset vector the CPU fetches comes from the RIA window, not from the kernel
image's vector section, so boot only works when the firmware programs the
window with the kernel entry point.
"""

RIA_WINDOW_LO = 0xFFE0
RIA_WINDOW_HI = 0xFFFF
RIA_REG_COUNT = 0x20

RIA_READY = 0x00
RIA_TX = 0x01
RIA_RX = 0x02
RIA_RW0 = 0x04
RIA_RW0_STEP = 0x05
RIA_RW0_ADDR = 0x06  # little-endian 16-bit at regs[6:8]
RIA_RW1 = 0x08
RIA_RW1_STEP = 0x09
RIA_RW1_ADDR = 0x0A  # little-endian 16-bit at regs[10:12]
RIA_XSTACK = 0x0C
RIA_STOR_CTL = 0x03  # storage service command / status
RIA_OP = 0x0F
RIA_IRQ = 0x10
RIA_NMI_VEC = 0x1A  # $FFFA/$FFFB
RIA_RESET_VEC = 0x1C  # $FFFC/$FFFD
RIA_IRQ_VEC = 0x1E  # $FFFE/$FFFF

RIA_TX_READY = 0x80
RIA_RX_READY = 0x40


class Ria:
    """Model of the RIA's 32-byte register file and XRAM windows."""

    def __init__(self):
        self.regs = bytearray(RIA_REG_COUNT)
        self.xram = bytearray(0x10000)
        self.rx = bytearray()
        self.tx = bytearray()
        self.xstack = bytearray(0x200)
        self.xstack_ptr = 0x200
        # Console ABI v1: TX always ready until a real FIFO is modelled.
        self.tx_ready = True
        # Storage ABI v1: the control register queues one command. The
        # object assigned to `storage` must expose execute(xram, command) and
        # return a storage status. Reads of the busy register run it the way
        # the RIA main loop does, outside any bus phase.
        self.storage = None
        self.management = None
        self.storage_pending = False
        self.storage_command = 0
        self.storage_status = 0
        self.storage_poll_delay = 0
        self._storage_busy_reads = 0

    def read(self, index):
        index &= 0x1F
        if index == RIA_READY:
            flags = 0
            if self.tx_ready:
                flags |= RIA_TX_READY
            if self.rx:
                flags |= RIA_RX_READY
            return flags
        if index == RIA_RX:
            value = self.rx.pop(0) if self.rx else 0
            return value
        if index == RIA_RW0:
            addr = self.regs[RIA_RW0_ADDR] | (self.regs[RIA_RW0_ADDR + 1] << 8)
            value = self.xram[addr]
            self._step_addr(RIA_RW0_ADDR, RIA_RW0_STEP)
            return value
        if index == RIA_RW1:
            addr = self.regs[RIA_RW1_ADDR] | (self.regs[RIA_RW1_ADDR + 1] << 8)
            value = self.xram[addr]
            self._step_addr(RIA_RW1_ADDR, RIA_RW1_STEP)
            return value
        if index == RIA_XSTACK:
            value = self.xstack[self.xstack_ptr]
            if self.xstack_ptr < 0x200:
                self.xstack_ptr += 1
            return value
        if index == RIA_IRQ:
            # The CPU reads the raw register byte. During the memory-load
            # bootstrap this holds loop code; in normal operation the host
            # publishes IRQ flags into it. Edge-triggered ack is host-side.
            return self.regs[RIA_IRQ]
        if index == RIA_STOR_CTL:
            self._storage_step()
            return 0x80 if self.storage_pending else (self.storage_status & 0x3F)
        return self.regs[index]

    def write(self, index, value):
        index &= 0x1F
        value &= 0xFF
        if index == RIA_TX:
            self.tx.append(value)
            return
        if index == RIA_RX:
            self.rx.append(value)
            return
        if index == RIA_RW0:
            addr = self.regs[RIA_RW0_ADDR] | (self.regs[RIA_RW0_ADDR + 1] << 8)
            self.xram[addr] = value
            self._step_addr(RIA_RW0_ADDR, RIA_RW0_STEP)
            return
        if index == RIA_RW1:
            addr = self.regs[RIA_RW1_ADDR] | (self.regs[RIA_RW1_ADDR + 1] << 8)
            self.xram[addr] = value
            self._step_addr(RIA_RW1_ADDR, RIA_RW1_STEP)
            return
        if index == RIA_XSTACK:
            if self.xstack_ptr > 0:
                self.xstack_ptr -= 1
                self.xstack[self.xstack_ptr] = value
            return
        if index == RIA_IRQ:
            # Enable-mask write; the byte is stored raw so the bootstrap loop
            # can also use this register as code.
            self.regs[RIA_IRQ] = value
            return
        if index == RIA_STOR_CTL:
            if not self.storage_pending:
                self.storage_command = value & 0x7F
                self.storage_pending = True
                self.storage_status = 0x80
                self._storage_busy_reads = self.storage_poll_delay
            return
        self.regs[index] = value

    def _storage_step(self):
        if not self.storage_pending:
            return
        if self._storage_busy_reads > 0:
            self._storage_busy_reads -= 1
            return
        if self.storage_command in (0x60,0x61):
            self.storage_status = self.management.execute(self.xram,self.storage_command) if self.management else 7
            if not self.management:self.xram[0xF100]=0
        elif self.storage is None:
            self.storage_status = 7  # unsupported
            self.xram[0xF100] = 0    # no stale payload for a refused command
        else:
            self.storage_status = self.storage.execute(
                self.xram, self.storage_command) & 0x3F
        self.storage_pending = False

    def _step_addr(self, addr_index, step_index):
        step = self.regs[step_index]
        if step >= 0x80:
            step -= 0x100
        addr = self.regs[addr_index] | (self.regs[addr_index + 1] << 8)
        addr = (addr + step) & 0xFFFF
        self.regs[addr_index] = addr & 0xFF
        self.regs[addr_index + 1] = addr >> 8

    def set_reset_vector(self, addr):
        self.regs[RIA_RESET_VEC] = addr & 0xFF
        self.regs[RIA_RESET_VEC + 1] = addr >> 8

    def feed_rx(self, data):
        self.rx.extend(data)


class Machine:
    def __init__(self):
        self.sram = bytearray(0x10000)
        self.ria = Ria()

    def load_image(self, image):
        """Load a kernel image (offsets 0x0200..0xFFFF) into the model.

        Bytes below $FFE0 land in SRAM. The vectors embedded in the image are
        used only to program the RIA's vector registers, mirroring what the
        real firmware does before it releases reset.
        """
        assert len(image) == 0x10000 - 0x0200, len(image)
        base = 0x0200
        for offset, byte in enumerate(image):
            addr = base + offset
            if addr < RIA_WINDOW_LO:
                self.sram[addr] = byte
        reset = image[0xFFFC - base] | (image[0xFFFD - base] << 8)
        nmi = image[0xFFFA - base] | (image[0xFFFB - base] << 8)
        irq = image[0xFFFE - base] | (image[0xFFFF - base] << 8)
        self.ria.regs[RIA_NMI_VEC] = nmi & 0xFF
        self.ria.regs[RIA_NMI_VEC + 1] = nmi >> 8
        self.ria.set_reset_vector(reset)
        self.ria.regs[RIA_IRQ_VEC] = irq & 0xFF
        self.ria.regs[RIA_IRQ_VEC + 1] = irq >> 8
        return reset

    def read(self, addr):
        if RIA_WINDOW_LO <= addr <= RIA_WINDOW_HI:
            return self.ria.read(addr - RIA_WINDOW_LO)
        return self.sram[addr]

    def write(self, addr, value):
        if RIA_WINDOW_LO <= addr <= RIA_WINDOW_HI:
            self.ria.write(addr - RIA_WINDOW_LO, value)
        else:
            self.sram[addr] = value & 0xFF
