//! Linux 1.0 kernel/dma.c equivalent: DMA channel reservation table.
pub const MAX_DMA_CHANNELS: usize = 8;

#[derive(Copy, Clone)]
struct DmaChan {
    used: bool,
    owner: [u8; 24],
    phys_addr: u64,
    length: u32,
}

const EMPTY_CHAN: DmaChan = DmaChan {
    used: false,
    owner: [0u8; 24],
    phys_addr: 0,
    length: 0,
};

static mut CHANNELS: [DmaChan; MAX_DMA_CHANNELS] = [EMPTY_CHAN; MAX_DMA_CHANNELS];

#[no_mangle]
pub unsafe extern "C" fn dma_request_channel(ch: usize, name: *const u8) -> i32 {
    if ch >= MAX_DMA_CHANNELS || CHANNELS[ch].used {
        return -16; /* EBUSY */
    }
    CHANNELS[ch].used = true;
    CHANNELS[ch].phys_addr = 0;
    CHANNELS[ch].length = 0;
    if !name.is_null() {
        let mut i = 0;
        while i < 23 && *name.add(i) != 0 {
            CHANNELS[ch].owner[i] = *name.add(i);
            i += 1;
        }
        CHANNELS[ch].owner[i] = 0;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn dma_free_channel(ch: usize) -> i32 {
    if ch >= MAX_DMA_CHANNELS || !CHANNELS[ch].used {
        return -22;
    }
    CHANNELS[ch] = EMPTY_CHAN;
    0
}

#[no_mangle]
pub unsafe extern "C" fn dma_set_buffer(ch: usize, phys_addr: u64, length: u32) -> i32 {
    if ch >= MAX_DMA_CHANNELS || !CHANNELS[ch].used {
        return -22;
    }
    CHANNELS[ch].phys_addr = phys_addr;
    CHANNELS[ch].length = length;
    0
}
