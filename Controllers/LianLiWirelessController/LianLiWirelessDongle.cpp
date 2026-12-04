/*---------------------------------------------------------*\
| LianLiWirelessDongle.cpp                                  |
|                                                           |
|   Lian Li wireless TX + RX dongle driver. Protocol        |
|   adapted from the lian-li-linux project (MIT, sgtaziz).  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <cstring>
#include <libusb.h>
#include "LianLiWirelessDongle.h"
#include "LogManager.h"

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace LianLiWireless
{

/*---------------------------------------------------------*\
| Status message                                            |
\*---------------------------------------------------------*/
namespace
{
    std::mutex  status_mutex;
    std::string status_message;

    const unsigned int  USB_TIMEOUT_MS          = 1000;
    const auto          LIVENESS                = 15s;
    const auto          POLL_IDLE               = 5s;
    const auto          POLL_BUSY               = 1s;
    const auto          FAN_KEEPALIVE           = 1s;   /* fans fall back to default if PWM goes quiet */
    const auto          FAN_REQUEST_TIMEOUT     = 10s;  /* fan engine gone: hand the fans back         */
    const auto          REOPEN_INTERVAL         = 5s;
    const auto          MB_SYNC_RETRY           = 2s;

    bool IsValidChannel(uint8_t channel)
    {
        return(channel >= 1 && channel <= 39);
    }

    uint8_t NextSequence(uint8_t value)
    {
        return((value <= 253) ? (uint8_t)(value + 1) : (uint8_t)1);
    }
}

std::string GetStatusMessage()
{
    std::lock_guard<std::mutex> lock(status_mutex);
    return(status_message);
}

void SetStatusMessage(const std::string& message)
{
    std::lock_guard<std::mutex> lock(status_mutex);
    status_message = message;
}

std::mutex              Dongle::instance_mutex;
std::weak_ptr<Dongle>   Dongle::instance;

/*---------------------------------------------------------*\
| Lifetime                                                  |
\*---------------------------------------------------------*/
std::shared_ptr<Dongle> Dongle::Acquire()
{
    std::lock_guard<std::mutex> lock(instance_mutex);

    std::shared_ptr<Dongle> existing = instance.lock();
    if(existing)
    {
        return(existing);
    }

    std::shared_ptr<Dongle> dongle(new Dongle());

    if(!dongle->Open())
    {
        return(nullptr);
    }

    dongle->running = true;
    dongle->worker  = std::thread(&Dongle::WorkerThread, dongle.get());

    instance = dongle;
    return(dongle);
}

std::shared_ptr<Dongle> Dongle::Existing()
{
    std::lock_guard<std::mutex> lock(instance_mutex);

    return(instance.lock());
}

Dongle::Dongle()
{
}

Dongle::~Dongle()
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        running = false;
    }
    state_cv.notify_all();

    if(worker.joinable())
    {
        worker.join();
    }

    std::lock_guard<std::mutex> lock(usb_mutex);
    Close();
}

std::string Dongle::GetLocation() const
{
    return("Lian Li Wireless: " + tx_path);
}

/*---------------------------------------------------------*\
| USB                                                       |
\*---------------------------------------------------------*/
namespace
{
    bool EndpointIsInterrupt(libusb_device* device, uint8_t address)
    {
        libusb_config_descriptor* config = nullptr;
        bool                      result = false;

        if(libusb_get_active_config_descriptor(device, &config) != LIBUSB_SUCCESS || config == nullptr)
        {
            return(false);
        }

        for(uint8_t i = 0; i < config->bNumInterfaces; i++)
        {
            const libusb_interface& iface = config->interface[i];
            for(int a = 0; a < iface.num_altsetting; a++)
            {
                const libusb_interface_descriptor& desc = iface.altsetting[a];
                for(uint8_t e = 0; e < desc.bNumEndpoints; e++)
                {
                    if(desc.endpoint[e].bEndpointAddress == address
                    && (desc.endpoint[e].bmAttributes & 0x03) == LIBUSB_TRANSFER_TYPE_INTERRUPT)
                    {
                        result = true;
                    }
                }
            }
        }

        libusb_free_config_descriptor(config);
        return(result);
    }

    /*-----------------------------------------------------*\
    | Open the first device matching one of the IDs.        |
    | in_use is set when the device exists but another app  |
    | (normally L-Connect 3) holds it.                      |
    \*-----------------------------------------------------*/
    /* Set when a receiver is plugged in but Windows has no USB driver for it */
    bool no_driver = false;

    libusb_device_handle* OpenFirst(libusb_context* ctx, const uint16_t ids[2][2], bool& interrupt, bool& in_use, std::string& path)
    {
        libusb_device**         list   = nullptr;
        libusb_device_handle*   handle = nullptr;
        ssize_t                 count  = libusb_get_device_list(ctx, &list);

        for(ssize_t i = 0; i < count && handle == nullptr; i++)
        {
            libusb_device_descriptor desc;
            if(libusb_get_device_descriptor(list[i], &desc) != LIBUSB_SUCCESS)
            {
                continue;
            }

            bool match = false;
            for(int id = 0; id < 2; id++)
            {
                if(desc.idVendor == ids[id][0] && desc.idProduct == ids[id][1])
                {
                    match = true;
                }
            }
            if(!match)
            {
                continue;
            }

            libusb_device_handle* candidate = nullptr;
            int ret = libusb_open(list[i], &candidate);
            if(ret != LIBUSB_SUCCESS)
            {
                LOG_WARNING("[Lian Li Wireless] Could not open %04X:%04X: %s", desc.idVendor, desc.idProduct, libusb_error_name(ret));
                if(ret == LIBUSB_ERROR_ACCESS || ret == LIBUSB_ERROR_BUSY)
                {
                    in_use = true;
                }
                else if(ret == LIBUSB_ERROR_NOT_SUPPORTED || ret == LIBUSB_ERROR_NOT_FOUND)
                {
                    no_driver = true;
                }
                continue;
            }

            libusb_set_auto_detach_kernel_driver(candidate, 1);

            ret = libusb_claim_interface(candidate, 0);
            if(ret != LIBUSB_SUCCESS)
            {
                LOG_WARNING("[Lian Li Wireless] Could not claim %04X:%04X: %s", desc.idVendor, desc.idProduct, libusb_error_name(ret));
                in_use = true;
                libusb_close(candidate);
                continue;
            }

            interrupt = EndpointIsInterrupt(list[i], LianLiWireless::EP_IN);

            char buf[32];
            snprintf(buf, sizeof(buf), "%04X:%04X bus %u port %u", desc.idVendor, desc.idProduct,
                     libusb_get_bus_number(list[i]), libusb_get_port_number(list[i]));
            path   = buf;
            handle = candidate;
        }

        if(list != nullptr)
        {
            libusb_free_device_list(list, 1);
        }

        return(handle);
    }
}

bool Dongle::Open()
{
    if(context == nullptr && libusb_init(&context) != LIBUSB_SUCCESS)
    {
        context = nullptr;
        return(false);
    }

    bool        tx_in_use = false;
    bool        rx_in_use = false;
    std::string rx_path;

    no_driver = false;
    tx = OpenFirst(context, TX_IDS, tx_interrupt, tx_in_use, tx_path);
    rx = OpenFirst(context, RX_IDS, rx_interrupt, rx_in_use, rx_path);

    if(tx == nullptr || rx == nullptr)
    {
        if(tx_in_use || rx_in_use)
        {
            SetStatusMessage("Your Lian Li wireless receiver is being used by L-Connect 3. "
                             "Quit L-Connect 3 (including its tray icon) and your wireless fans and Strimers will appear here by themselves.");
            LOG_WARNING("[Lian Li Wireless] Dongle is in use by another application");
        }
        else if(no_driver)
        {
            SetStatusMessage("Windows hasn't set up a driver for your Lian Li wireless receiver yet. Install L-Connect 3 once "
                             "(it sets the driver up), then quit it: TrapShack RGB uses the receiver from then on.");
            LOG_WARNING("[Lian Li Wireless] Dongle has no usable USB driver");
        }
        else if(tx != nullptr || rx != nullptr)
        {
            SetStatusMessage("Only one of the two Lian Li wireless dongles was found. Plug in both the TX and RX dongles.");
            LOG_WARNING("[Lian Li Wireless] Only one dongle of the TX/RX pair is connected");
        }
        Close();
        return(false);
    }

    Flush(rx, rx_interrupt);

    if(!DiscoverMaster(9000))
    {
        SetStatusMessage("The Lian Li wireless receiver did not answer. Unplug both dongles and plug them back in.");
        LOG_WARNING("[Lian Li Wireless] TX dongle did not report its address");
        Close();
        return(false);
    }

    SetStatusMessage("");
    LOG_INFO("[Lian Li Wireless] Connected, master %s on channel %u", MacToString(master_mac).c_str(), master_channel);
    return(true);
}

void Dongle::Close()
{
    if(tx != nullptr)
    {
        libusb_release_interface(tx, 0);
        libusb_close(tx);
        tx = nullptr;
    }

    if(rx != nullptr)
    {
        libusb_release_interface(rx, 0);
        libusb_close(rx);
        rx = nullptr;
    }

    if(context != nullptr)
    {
        libusb_exit(context);
        context = nullptr;
    }
}

bool Dongle::Write(libusb_device_handle* dev, bool interrupt, const uint8_t* data, size_t size, unsigned int timeout_ms)
{
    if(dev == nullptr)
    {
        return(false);
    }

    int transferred = 0;
    int ret;

    if(interrupt)
    {
        ret = libusb_interrupt_transfer(dev, EP_OUT, (unsigned char*)data, (int)size, &transferred, timeout_ms);
    }
    else
    {
        ret = libusb_bulk_transfer(dev, EP_OUT, (unsigned char*)data, (int)size, &transferred, timeout_ms);
    }

    return(ret == LIBUSB_SUCCESS && transferred == (int)size);
}

int Dongle::Read(libusb_device_handle* dev, bool interrupt, uint8_t* data, size_t size, unsigned int timeout_ms)
{
    if(dev == nullptr)
    {
        return(-1);
    }

    int transferred = 0;
    int ret;

    if(interrupt)
    {
        ret = libusb_interrupt_transfer(dev, EP_IN, data, (int)size, &transferred, timeout_ms);
    }
    else
    {
        ret = libusb_bulk_transfer(dev, EP_IN, data, (int)size, &transferred, timeout_ms);
    }

    if(ret == LIBUSB_ERROR_TIMEOUT)
    {
        return(transferred);
    }

    return((ret == LIBUSB_SUCCESS) ? transferred : -1);
}

void Dongle::Flush(libusb_device_handle* dev, bool interrupt)
{
    uint8_t buf[512];

    for(int i = 0; i < 32; i++)
    {
        if(Read(dev, interrupt, buf, sizeof(buf), 5) <= 0)
        {
            break;
        }
    }
}

/*---------------------------------------------------------*\
| Ask the TX dongle for its address. Channel 8 is the       |
| default; others are scanned as a fallback.                |
\*---------------------------------------------------------*/
bool Dongle::DiscoverMaster(unsigned int budget_ms)
{
    std::vector<uint8_t> channels;
    channels.push_back(8);
    channels.push_back(8);
    channels.push_back(8);
    for(uint8_t ch = 2; ch <= 38; ch += 2)
    {
        if(ch != 8)
        {
            channels.push_back(ch);
        }
    }
    for(uint8_t ch = 1; ch <= 39; ch += 2)
    {
        channels.push_back(ch);
    }

    Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(budget_ms);
    unsigned int      write_failures = 0;

    for(uint8_t channel : channels)
    {
        if(Clock::now() > deadline)
        {
            break;
        }

        Flush(tx, tx_interrupt);

        uint8_t cmd[USB_PACKET_SIZE] = {};
        cmd[0] = USB_CMD_GET_MAC;
        cmd[1] = channel;

        if(!Write(tx, tx_interrupt, cmd, sizeof(cmd), USB_TIMEOUT_MS))
        {
            if(++write_failures >= 3)
            {
                return(false);
            }
            continue;
        }
        write_failures = 0;

        uint8_t resp[USB_PACKET_SIZE] = {};
        int     len = Read(tx, tx_interrupt, resp, sizeof(resp), 500);

        if(len < 13 || resp[0] != USB_CMD_GET_MAC)
        {
            continue;
        }

        bool     nonzero = false;
        for(int i = 1; i < 7; i++)
        {
            if(resp[i] != 0)
            {
                nonzero = true;
            }
        }

        uint32_t clock = ((uint32_t)resp[7] << 24) | ((uint32_t)resp[8] << 16) | ((uint32_t)resp[9] << 8) | resp[10];

        if(!nonzero || clock <= 1)
        {
            continue;
        }

        std::copy(resp + 1, resp + 7, master_mac.begin());
        master_channel = channel;
        return(true);
    }

    return(false);
}

/*---------------------------------------------------------*\
| GetDev: the RX dongle lists every wireless device it      |
| hears, in pages of up to 10 records                       |
\*---------------------------------------------------------*/
bool Dongle::Poll(std::vector<DeviceInfo>& devices, std::vector<Mac>& masters)
{
    devices.clear();
    masters.clear();

    if(rx == nullptr)
    {
        return(false);
    }

    uint8_t pages = (std::max<uint8_t>)(1, (std::min<uint8_t>)(26, rx_pages));

    uint8_t cmd[USB_PACKET_SIZE] = {};
    cmd[0] = USB_CMD_SEND_RF;
    cmd[1] = pages;

    Flush(rx, rx_interrupt);

    if(!Write(rx, rx_interrupt, cmd, sizeof(cmd), USB_TIMEOUT_MS))
    {
        return(false);
    }

    std::vector<uint8_t> response((size_t)pages * 512);
    size_t               total   = 0;
    unsigned int         timeout = 100;

    while(total < response.size())
    {
        uint8_t chunk[64];
        int     len = Read(rx, rx_interrupt, chunk, sizeof(chunk), timeout);

        if(len < 0)
        {
            return(false);
        }
        if(len == 0)
        {
            break;
        }

        size_t n = (std::min)((size_t)len, response.size() - total);
        memcpy(response.data() + total, chunk, n);
        total  += n;
        timeout = 10;
    }

    if(total < 4 || response[0] != USB_CMD_SEND_RF)
    {
        return(false);
    }

    size_t records = (std::min<size_t>)(response[1], (size_t)pages * 10);

    if(total < 4 + records * DEVICE_RECORD_SIZE)
    {
        return(false);
    }

    rx_pages = (uint8_t)(std::max)(1, (response[1] + 9) / 10);

    for(size_t i = 0; i < records; i++)
    {
        const uint8_t* record = response.data() + 4 + i * DEVICE_RECORD_SIZE;
        DeviceInfo     info;
        Mac            master;

        if(ParseDeviceRecord(record, info))
        {
            devices.push_back(info);
        }
        else if(ParseMasterRecord(record, master) && master != master_mac)
        {
            masters.push_back(master);
        }
    }

    return(true);
}

/*---------------------------------------------------------*\
| Send one 240-byte RF frame as four 64-byte USB writes     |
\*---------------------------------------------------------*/
bool Dongle::SendRfFrame(uint8_t channel, uint8_t rx_target, const uint8_t* rf_data)
{
    Mac     target;
    uint8_t opcode = rf_data[1];
    std::copy(rf_data + 2, rf_data + 8, target.begin());

    if(target != last_target || opcode != last_opcode)
    {
        auto gap     = (last_opcode == RF_SET_RGB) ? 10ms : 5ms;
        auto elapsed = Clock::now() - last_sent;
        if(elapsed < gap)
        {
            std::this_thread::sleep_for(gap - elapsed);
        }
    }

    bool ok = true;

    for(uint8_t chunk = 0; chunk < RF_CHUNKS && ok; chunk++)
    {
        uint8_t packet[USB_PACKET_SIZE] = {};
        packet[0] = USB_CMD_SEND_RF;
        packet[1] = chunk;
        packet[2] = channel;
        packet[3] = rx_target;
        memcpy(packet + 4, rf_data + chunk * RF_CHUNK_SIZE, RF_CHUNK_SIZE);

        ok = Write(tx, tx_interrupt, packet, sizeof(packet), USB_TIMEOUT_MS);
        std::this_thread::sleep_for(1ms);
    }

    last_target = target;
    last_opcode = opcode;
    last_sent   = Clock::now();
    return(ok);
}

bool Dongle::SendUpload(const DeviceInfo& device, const RgbUpload& upload)
{
    uint8_t      channel = IsValidChannel(device.channel) ? device.channel : master_channel;
    Clock::time_point started = Clock::now();

    for(size_t index = 0; index < upload.PacketCount(); index++)
    {
        if(Clock::now() - started > 3s)
        {
            return(false);
        }

        std::array<uint8_t, RF_DATA_SIZE> packet = BuildUploadPacket(upload, device.mac, master_mac, index);

        /*-------------------------------------------------*\
        | The header is repeated so a device that misses    |
        | one still starts the transfer                     |
        \*-------------------------------------------------*/
        int repeats = (index == 0) ? 4 : 1;

        for(int r = 0; r < repeats; r++)
        {
            if(!SendRfFrame(channel, device.rx_type, packet.data()))
            {
                return(false);
            }
            if(r + 1 < repeats)
            {
                std::this_thread::sleep_for(20ms);
            }
        }
    }

    return(true);
}

/*---------------------------------------------------------*\
| Devices following motherboard ARGB ignore uploads until   |
| that sync is switched off                                 |
\*---------------------------------------------------------*/
bool Dongle::SendMbSyncOff(const DeviceInfo& device)
{
    uint8_t slave_index = 0;
    uint8_t seq;

    {
        std::lock_guard<std::mutex> lock(state_mutex);

        for(size_t idx = 0; idx < poll_order.size(); idx++)
        {
            if(poll_order[idx] == device.mac)
            {
                slave_index = (uint8_t)idx;
            }
        }

        std::map<Mac, uint8_t>::iterator it = sync_seq.find(device.mac);
        seq = NextSequence((it != sync_seq.end()) ? it->second : device.cmd_seq);
        sync_seq[device.mac] = seq;
    }

    std::array<uint8_t, RF_DATA_SIZE> rf = {};
    rf[0] = RF_SELECT;
    rf[1] = RF_MB_LIGHT_SYNC;
    std::copy(device.mac.begin(), device.mac.end(), rf.begin() + 2);
    std::copy(master_mac.begin(), master_mac.end(), rf.begin() + 8);
    rf[14] = device.rx_type;
    rf[15] = master_channel;
    rf[16] = slave_index;
    rf[17] = seq;
    rf[20] = 0;

    uint8_t channel = IsValidChannel(device.channel) ? device.channel : master_channel;
    return(SendRfFrame(channel, device.rx_type, rf.data()));
}

/*---------------------------------------------------------*\
| Fan speed                                                 |
\*---------------------------------------------------------*/
std::vector<DeviceInfo> Dongle::GetFanDevices()
{
    std::vector<DeviceInfo>     out;
    std::lock_guard<std::mutex> lock(state_mutex);
    Clock::time_point           now = Clock::now();

    for(const Mac& mac : poll_order)
    {
        std::map<Mac, Seen>::iterator it = seen.find(mac);

        if(it != seen.end() && (now - it->second.when) < LIVENESS && it->second.info.master_mac == master_mac && HasFans(it->second.info))
        {
            out.push_back(it->second.info);
        }
    }

    return(out);
}

void Dongle::SetFanSpeed(const Mac& mac, unsigned int fan_percent, unsigned int pump_percent)
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        FanTarget&                  target = fan_targets[mac];

        if(target.release || target.fan_percent != fan_percent || target.pump_percent != pump_percent)
        {
            target.dirty = true;
        }

        target.fan_percent  = fan_percent;
        target.pump_percent = pump_percent;
        target.release      = false;
        target.last_request = Clock::now();
    }

    state_cv.notify_all();
}

void Dongle::ReleaseFans(const Mac& mac)
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        std::map<Mac, FanTarget>::iterator it = fan_targets.find(mac);

        if(it == fan_targets.end())
        {
            return;
        }

        it->second.release = true;
        it->second.dirty   = true;
    }

    state_cv.notify_all();
}

/*---------------------------------------------------------*\
| One PWM frame, addressed like the vendor software: the    |
| device's own RF address, our receiver, and its position   |
| among the devices bound to it (1-based)                   |
\*---------------------------------------------------------*/
bool Dongle::SendFanPwm(const DeviceInfo& device, const std::array<uint8_t, 4>& pwm)
{
    uint8_t slot = 1;

    {
        std::lock_guard<std::mutex> lock(state_mutex);

        for(size_t idx = 0; idx < poll_order.size(); idx++)
        {
            if(poll_order[idx] == device.mac)
            {
                slot = (uint8_t)(idx + 1);
            }
        }
    }

    std::array<uint8_t, RF_DATA_SIZE> rf = {};
    rf[0] = RF_SELECT;
    rf[1] = RF_PWM_CMD;
    std::copy(device.mac.begin(), device.mac.end(), rf.begin() + 2);
    std::copy(master_mac.begin(), master_mac.end(), rf.begin() + 8);
    rf[14] = device.rx_type;
    rf[15] = master_channel;
    rf[16] = slot;
    std::copy(pwm.begin(), pwm.end(), rf.begin() + 17);

    uint8_t channel = IsValidChannel(device.channel) ? device.channel : master_channel;
    return(SendRfFrame(channel, device.rx_type, rf.data()));
}

/*---------------------------------------------------------*\
| Poll and remember what the receiver hears. Caller holds   |
| usb_mutex.                                                |
\*---------------------------------------------------------*/
bool Dongle::PollAndRecord()
{
    std::vector<DeviceInfo> devices;
    std::vector<Mac>        masters;

    if(!Poll(devices, masters))
    {
        return(false);
    }

    std::lock_guard<std::mutex> lock(state_mutex);
    Clock::time_point now = Clock::now();

    poll_order.clear();
    for(const DeviceInfo& info : devices)
    {
        seen[info.mac] = { info, now };
        if(info.master_mac == master_mac)
        {
            poll_order.push_back(info.mac);
        }
    }

    for(const Mac& master : masters)
    {
        masters_seen[master] = now;
    }

    return(true);
}

/*---------------------------------------------------------*\
| Discovery                                                 |
\*---------------------------------------------------------*/
std::vector<DeviceInfo> Dongle::DiscoverBoundDevices(unsigned int settle_ms)
{
    Clock::time_point started      = Clock::now();
    Clock::time_point deadline     = started + std::chrono::milliseconds(settle_ms);
    size_t            last_count   = 0;
    unsigned int      stable_polls = 0;
    std::map<Mac, DeviceInfo> found;

    while(Clock::now() < deadline && stable_polls < 3)
    {
        bool ok;
        {
            std::lock_guard<std::mutex> lock(usb_mutex);
            ok = PollAndRecord();
        }

        if(ok)
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            for(const std::pair<const Mac, Seen>& entry : seen)
            {
                if(entry.second.when >= started && entry.second.info.master_mac == master_mac)
                {
                    found[entry.first] = entry.second.info;
                }
            }
        }

        stable_polls = (ok && found.size() == last_count && found.size() > 0) ? stable_polls + 1 : 0;
        last_count   = found.size();

        std::this_thread::sleep_for(250ms);
    }

    std::vector<DeviceInfo> result;
    result.reserve(found.size());
    for(const std::pair<const Mac, DeviceInfo>& entry : found)
    {
        result.push_back(entry.second);
    }

    if(result.empty())
    {
        SetStatusMessage("Your Lian Li wireless receiver is connected, but no fans or Strimers are paired to it yet. "
                         "Use Pair wireless devices on the Devices page.");
    }

    return(result);
}

void Dongle::SetCallbacks(std::function<void(const DeviceInfo&)> new_device_cb,
                          std::function<void(const Mac&)>        unpaired_cb,
                          std::function<void()>                  changed_cb)
{
    std::lock_guard<std::mutex> lock(state_mutex);
    on_new_device = new_device_cb;
    on_unpaired   = unpaired_cb;
    on_changed    = changed_cb;
}

void Dongle::BeginDetection()
{
    std::lock_guard<std::mutex> lock(state_mutex);
    detecting = true;
}

void Dongle::EndDetection(const std::vector<DeviceInfo>& reported)
{
    std::lock_guard<std::mutex> lock(state_mutex);

    /*-----------------------------------------------------*\
    | A rescan deletes every controller first, so the set   |
    | of reported devices starts again from this scan       |
    \*-----------------------------------------------------*/
    announced.clear();
    for(const DeviceInfo& info : reported)
    {
        announced.insert(info.mac);
    }
    bound_sightings.clear();
    detecting = false;
}

void Dongle::SetTarget(const Mac& mac, std::shared_ptr<RgbUpload> upload)
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        Target& target   = targets[mac];
        target.upload    = upload;
        target.fresh     = true;
        target.confirmed = false;
        target.attempts  = 0;
    }
    state_cv.notify_all();
}

void Dongle::QueueCommand(int id, bool pair, const Mac& mac)
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        commands.push_back({ id, pair, mac });
        snapshot.busy = true;
    }
    state_cv.notify_all();
}

void Dongle::WatchClosely(unsigned int seconds)
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        watch_until = Clock::now() + std::chrono::seconds(seconds);
    }
    state_cv.notify_all();
}

Dongle::Snapshot Dongle::GetSnapshot()
{
    std::lock_guard<std::mutex> lock(state_mutex);
    return(snapshot);
}

/*---------------------------------------------------------*\
| Pairing state of a device. Caller holds state_mutex.      |
\*---------------------------------------------------------*/
Dongle::PairState Dongle::StateOf(const DeviceInfo& info, Clock::time_point now)
{
    static const Mac zero = {};

    if(info.master_mac == master_mac)
    {
        return(PAIR_STATE_PAIRED);
    }

    if(info.master_mac == zero)
    {
        return(PAIR_STATE_AVAILABLE);
    }

    std::map<Mac, Clock::time_point>::iterator it = masters_seen.find(info.master_mac);
    if(it != masters_seen.end() && now - it->second < LIVENESS)
    {
        return(PAIR_STATE_OTHER_PC);
    }

    return(PAIR_STATE_AVAILABLE);
}

/*---------------------------------------------------------*\
| Rebuild the pairing snapshot. Returns true if it changed. |
| Caller holds state_mutex.                                 |
\*---------------------------------------------------------*/
bool Dongle::UpdateSnapshot()
{
    Clock::time_point   now = Clock::now();
    std::vector<Nearby> nearby;

    for(const std::pair<const Mac, Seen>& entry : seen)
    {
        if(now - entry.second.when < LIVENESS)
        {
            nearby.push_back({ entry.second.info, StateOf(entry.second.info, now) });
        }
    }

    bool changed = (nearby.size() != snapshot.nearby.size());

    for(size_t i = 0; !changed && i < nearby.size(); i++)
    {
        changed = nearby[i].info.mac        != snapshot.nearby[i].info.mac
               || nearby[i].state           != snapshot.nearby[i].state
               || nearby[i].info.total_leds != snapshot.nearby[i].info.total_leds;
    }

    snapshot.nearby = nearby;
    return(changed);
}

/*---------------------------------------------------------*\
| Pair (or unpair) one device. Caller holds usb_mutex.      |
\*---------------------------------------------------------*/
bool Dongle::DoBind(const Mac& mac, bool pair, std::string& message)
{
    static const Mac zero = {};

    DeviceInfo  device;
    uint8_t     target_rx   = 0;
    uint8_t     slot        = 0;
    Mac         target_master = pair ? master_mac : zero;

    {
        std::lock_guard<std::mutex> lock(state_mutex);
        Clock::time_point now = Clock::now();

        std::map<Mac, Seen>::iterator it = seen.find(mac);
        if(it == seen.end() || now - it->second.when > LIVENESS)
        {
            message = "That device isn't answering. Make sure it's powered on and close to the receiver, then try again.";
            return(false);
        }

        device = it->second.info;
        PairState state = StateOf(device, now);

        if(state == PAIR_STATE_OTHER_PC)
        {
            message = "That device is paired to another Lian Li receiver that is switched on. Unpair it there first, or switch that PC off.";
            return(false);
        }

        if(pair)
        {
            if(state == PAIR_STATE_PAIRED)
            {
                message = "Already paired.";
                return(true);
            }

            size_t       bound    = 0;
            size_t       strimers = 0;
            std::set<uint8_t> used_rx;

            for(const std::pair<const Mac, Seen>& entry : seen)
            {
                if(entry.first != mac && entry.second.info.master_mac == master_mac && now - entry.second.when < LIVENESS)
                {
                    bound++;
                    if(entry.second.info.family == FAMILY_STRIMER)
                    {
                        strimers++;
                    }
                    used_rx.insert(entry.second.info.rx_type);
                }
            }

            if(bound >= MAX_BOUND_DEVICES)
            {
                message = "One receiver can hold up to 10 wireless devices. Unpair one first.";
                return(false);
            }

            if(device.family == FAMILY_STRIMER && strimers >= MAX_BOUND_STRIMERS)
            {
                message = "One receiver can hold up to 3 Strimers. Unpair one first.";
                return(false);
            }

            for(uint8_t rx_slot = 1; rx_slot < RX_SLOT_LIMIT; rx_slot++)
            {
                if(used_rx.count(rx_slot) == 0)
                {
                    target_rx = rx_slot;
                    break;
                }
            }

            if(target_rx == 0)
            {
                message = "The receiver has no free slots left. Unpair a device first.";
                return(false);
            }

            slot = (uint8_t)(bound + 1);
        }
        else if(state != PAIR_STATE_PAIRED)
        {
            message = "That device isn't paired to this PC.";
            return(true);
        }
    }

    /*-----------------------------------------------------*\
    | Bind frame, addressed by MAC to every RX slot (0xFF), |
    | on the channel the device reports                     |
    \*-----------------------------------------------------*/
    std::array<uint8_t, RF_DATA_SIZE> rf = {};
    rf[0] = RF_SELECT;
    rf[1] = RF_PWM_CMD;
    std::copy(mac.begin(), mac.end(), rf.begin() + 2);
    std::copy(target_master.begin(), target_master.end(), rf.begin() + 8);
    rf[14] = target_rx;
    rf[15] = master_channel;
    rf[16] = slot;
    std::copy(device.current_pwm.begin(), device.current_pwm.end(), rf.begin() + 17);

    uint8_t           send_channel = (device.channel == 0) ? master_channel : device.channel;
    Clock::time_point deadline     = Clock::now() + 5s;

    while(Clock::now() < deadline)
    {
        Clock::time_point sent_at = Clock::now();

        for(int i = 0; i < 6; i++)
        {
            SendRfFrame(send_channel, 0xFF, rf.data());
            std::this_thread::sleep_for(30ms);
        }

        std::this_thread::sleep_for(150ms);

        if(!PollAndRecord())
        {
            continue;
        }

        std::lock_guard<std::mutex> lock(state_mutex);
        std::map<Mac, Seen>::iterator it = seen.find(mac);

        if(it != seen.end() && it->second.when >= sent_at)
        {
            const DeviceInfo& now_info = it->second.info;

            bool converged = now_info.master_mac == target_master
                          && now_info.rx_type    == target_rx
                          && (target_rx == 0 || now_info.channel == master_channel);

            if(converged)
            {
                break;
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex);
        std::map<Mac, Seen>::iterator it = seen.find(mac);
        bool converged = it != seen.end() && it->second.info.master_mac == target_master;

        if(!converged)
        {
            message = pair ? "The device didn't respond to pairing. Move it closer to the receiver and try again."
                           : "The device didn't respond. Make sure it's powered on and try again.";
            return(false);
        }
    }

    SendSaveConfig();

    message = pair ? "Paired." : "Unpaired.";
    LOG_INFO("[Lian Li Wireless] %s %s", pair ? "Paired" : "Unpaired", MacToString(mac).c_str());
    return(true);
}

/*---------------------------------------------------------*\
| Ask the receiver to store its pairing table               |
\*---------------------------------------------------------*/
bool Dongle::SendSaveConfig()
{
    std::array<uint8_t, RF_DATA_SIZE> rf = {};
    rf[0] = RF_SELECT;
    rf[1] = RF_SAVE_CONFIG;
    std::fill(rf.begin() + 2, rf.begin() + 8, 0xFF);
    std::copy(master_mac.begin(), master_mac.end(), rf.begin() + 8);
    rf[14] = 0xFF;

    bool ok = true;
    for(int i = 0; i < 3; i++)
    {
        ok = SendRfFrame(master_channel, 0xFF, rf.data()) && ok;
        std::this_thread::sleep_for(200ms);
    }
    return(ok);
}

/*---------------------------------------------------------*\
| Run queued pair / unpair commands. Called by the worker   |
| with no locks held.                                       |
\*---------------------------------------------------------*/
void Dongle::ProcessCommands()
{
    while(true)
    {
        Command cmd;
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            if(commands.empty())
            {
                snapshot.busy = false;
                return;
            }
            cmd = commands.front();
            commands.pop_front();
            snapshot.busy = true;
        }

        std::string message;
        bool        ok;
        {
            std::lock_guard<std::mutex> lock(usb_mutex);
            ok = DoBind(cmd.mac, cmd.pair, message);
        }

        std::function<void(const Mac&)> unpaired_cb;
        std::function<void()>           changed_cb;
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            snapshot.result_id      = cmd.id;
            snapshot.result_ok      = ok;
            snapshot.result_message = message;
            snapshot.busy           = !commands.empty();
            UpdateSnapshot();

            if(ok && !cmd.pair)
            {
                announced.erase(cmd.mac);
                targets.erase(cmd.mac);
                unpaired_cb = on_unpaired;
            }
            changed_cb = on_changed;
        }

        /*-------------------------------------------------*\
        | Callbacks run without our locks held: they reach  |
        | into the device list, which calls back into us    |
        \*-------------------------------------------------*/
        if(unpaired_cb)
        {
            unpaired_cb(cmd.mac);
        }
        if(changed_cb)
        {
            changed_cb();
        }
    }
}

/*---------------------------------------------------------*\
| Report paired devices that were not there at detection    |
| (switched on later, or just paired). A device must be     |
| seen twice in a row so a half-heard record is ignored.    |
| Caller holds state_mutex; fills 'fresh' for the caller to |
| report once the lock is released.                         |
\*---------------------------------------------------------*/
void Dongle::CheckForNewDevices(std::vector<DeviceInfo>& fresh)
{
    if(detecting)
    {
        return;
    }

    Clock::time_point now = Clock::now();

    for(const std::pair<const Mac, Seen>& entry : seen)
    {
        const Mac& mac = entry.first;

        if(announced.count(mac) > 0)
        {
            continue;
        }

        if(entry.second.info.master_mac != master_mac || now - entry.second.when > POLL_IDLE + 1s)
        {
            bound_sightings.erase(mac);
            continue;
        }

        if(++bound_sightings[mac] >= 2)
        {
            announced.insert(mac);
            bound_sightings.erase(mac);
            fresh.push_back(entry.second.info);
        }
    }
}

/*---------------------------------------------------------*\
| Worker: sends new uploads straight away, runs pairing,    |
| then checks in on devices (every second while busy,       |
| every five seconds once settled) and re-sends anything a  |
| device has dropped. Blocking USB waits only, so CPU use   |
| stays near zero.                                          |
\*---------------------------------------------------------*/
void Dongle::WorkerThread()
{
    Clock::time_point next_poll   = Clock::now() + 1s;
    Clock::time_point next_reopen = Clock::now();
    bool              connected   = true;

    while(true)
    {
        struct Job
        {
            DeviceInfo                  device;
            std::shared_ptr<RgbUpload>  upload;
            bool                        mb_off;
        };

        struct FanJob
        {
            DeviceInfo                  device;
            std::array<uint8_t, 4>      pwm;
        };

        std::vector<Job>    jobs;
        std::vector<FanJob> fan_jobs;
        bool                do_poll;
        bool             has_commands;

        {
            std::unique_lock<std::mutex> lock(state_mutex);

            auto has_work = [this]()
            {
                if(!commands.empty())
                {
                    return(true);
                }
                for(const std::pair<const Mac, Target>& t : targets)
                {
                    if(t.second.fresh)
                    {
                        return(true);
                    }
                }
                return(false);
            };

            if(watch_until > Clock::now() && next_poll > Clock::now() + POLL_BUSY)
            {
                next_poll = Clock::now() + POLL_BUSY;
            }

            /*---------------------------------------------*\
            | Fan speeds: wake for new targets and for the  |
            | once-a-second keepalive                       |
            \*---------------------------------------------*/
            Clock::time_point wake = next_poll;

            for(const std::pair<const Mac, FanTarget>& f : fan_targets)
            {
                Clock::time_point due = f.second.dirty ? Clock::now() : (f.second.last_sent + FAN_KEEPALIVE);
                wake = (std::min)(wake, due);
            }

            auto fan_work = [this]()
            {
                for(const std::pair<const Mac, FanTarget>& f : fan_targets)
                {
                    if(f.second.dirty)
                    {
                        return(true);
                    }
                }
                return(false);
            };

            state_cv.wait_until(lock, wake, [&]() { return(!running || has_work() || fan_work()); });

            if(!running)
            {
                break;
            }

            Clock::time_point now = Clock::now();
            has_commands = !commands.empty();

            for(std::pair<const Mac, Target>& t : targets)
            {
                if(!t.second.fresh)
                {
                    continue;
                }

                t.second.fresh    = false;
                t.second.attempts = 1;
                t.second.next_try = now + 1500ms;

                std::map<Mac, Seen>::iterator s = seen.find(t.first);
                if(s != seen.end() && !s->second.info.mb_light_sync && t.second.upload)
                {
                    jobs.push_back({ s->second.info, t.second.upload, false });
                }

                if(next_poll > now + POLL_BUSY)
                {
                    next_poll = now + POLL_BUSY;
                }
            }

            do_poll = (now >= next_poll);

            /*---------------------------------------------*\
            | Fan frames due now                            |
            \*---------------------------------------------*/
            for(std::map<Mac, FanTarget>::iterator f = fan_targets.begin(); f != fan_targets.end();)
            {
                FanTarget& target = f->second;

                if(!target.release && (now - target.last_request) > FAN_REQUEST_TIMEOUT)
                {
                    target.release = true;
                    target.dirty   = true;
                }

                std::map<Mac, Seen>::iterator s = seen.find(f->first);
                bool alive = (s != seen.end()) && (now - s->second.when) < LIVENESS && s->second.info.master_mac == master_mac;

                if(target.release)
                {
                    /*-------------------------------------*\
                    | Back to the motherboard where the fan |
                    | supports it; others keep their speed  |
                    \*-------------------------------------*/
                    if(alive && SupportsMbPwmSync(s->second.info))
                    {
                        std::array<uint8_t, 4> sync;
                        sync.fill(PWM_MB_SYNC);
                        fan_jobs.push_back({ s->second.info, sync });
                    }

                    f = fan_targets.erase(f);
                    continue;
                }

                if(alive && (target.dirty || (now - target.last_sent) >= FAN_KEEPALIVE))
                {
                    fan_jobs.push_back({ s->second.info, BuildPwm(s->second.info, target.fan_percent, target.pump_percent) });
                    target.dirty     = false;
                    target.last_sent = now;
                }

                ++f;
            }

            /*---------------------------------------------*\
            | Fresh RPMs while fans are being driven        |
            \*---------------------------------------------*/
            if(!fan_targets.empty() && next_poll > now + POLL_BUSY)
            {
                next_poll = now + POLL_BUSY;
            }
        }

        if(connected && !fan_jobs.empty())
        {
            std::lock_guard<std::mutex> lock(usb_mutex);
            for(const FanJob& job : fan_jobs)
            {
                SendFanPwm(job.device, job.pwm);
            }
        }
        fan_jobs.clear();

        if(connected)
        {
            std::lock_guard<std::mutex> lock(usb_mutex);
            for(const Job& job : jobs)
            {
                SendUpload(job.device, *job.upload);
            }
        }
        jobs.clear();

        if(connected && has_commands)
        {
            ProcessCommands();
        }

        if(!do_poll)
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Poll the receiver                                 |
        \*-------------------------------------------------*/
        bool ok = false;

        {
            std::lock_guard<std::mutex> lock(usb_mutex);

            if(!connected && Clock::now() >= next_reopen)
            {
                Close();
                connected   = Open();
                next_reopen = Clock::now() + REOPEN_INTERVAL;
            }

            if(connected)
            {
                ok = PollAndRecord() || PollAndRecord();
                if(!ok)
                {
                    connected   = false;
                    next_reopen = Clock::now() + REOPEN_INTERVAL;
                    LOG_WARNING("[Lian Li Wireless] Receiver stopped answering, will retry");
                }
            }
        }

        std::vector<DeviceInfo>                 fresh_devices;
        std::function<void(const DeviceInfo&)>  new_device_cb;
        std::function<void()>                   changed_cb;

        {
            std::lock_guard<std::mutex> lock(state_mutex);
            Clock::time_point now     = Clock::now();
            bool              settled = true;

            for(std::pair<const Mac, Target>& t : targets)
            {
                if(!t.second.upload)
                {
                    continue;
                }

                std::map<Mac, Seen>::iterator s = seen.find(t.first);
                if(s == seen.end() || now - s->second.when > LIVENESS || s->second.info.master_mac != master_mac)
                {
                    continue;
                }

                const DeviceInfo& info = s->second.info;

                if(!info.mb_light_sync && info.effect_index == t.second.upload->effect_index)
                {
                    t.second.confirmed = true;
                    t.second.attempts  = 0;
                    continue;
                }

                t.second.confirmed = false;
                settled            = false;

                if(now < t.second.next_try)
                {
                    continue;
                }

                t.second.attempts++;

                auto backoff = std::chrono::milliseconds(1500);
                if(t.second.attempts > 3)
                {
                    unsigned int shift = (std::min)(4u, t.second.attempts - 3);
                    backoff = std::chrono::milliseconds(5000u << shift);
                }
                t.second.next_try = now + (info.mb_light_sync ? std::chrono::duration_cast<std::chrono::milliseconds>(MB_SYNC_RETRY) : backoff);

                jobs.push_back({ info, t.second.upload, info.mb_light_sync });
            }

            if(ok)
            {
                CheckForNewDevices(fresh_devices);
                new_device_cb = on_new_device;

                if(UpdateSnapshot())
                {
                    changed_cb = on_changed;
                }
            }

            bool watching = watch_until > now;
            next_poll = now + ((settled && connected && !watching) ? POLL_IDLE : POLL_BUSY);
        }

        if(connected && !jobs.empty())
        {
            std::lock_guard<std::mutex> lock(usb_mutex);
            for(const Job& job : jobs)
            {
                if(job.mb_off)
                {
                    SendMbSyncOff(job.device);
                }
                else
                {
                    SendUpload(job.device, *job.upload);
                }
            }
        }

        /*-------------------------------------------------*\
        | Report changes with no locks held                 |
        \*-------------------------------------------------*/
        if(new_device_cb)
        {
            for(const DeviceInfo& info : fresh_devices)
            {
                LOG_INFO("[Lian Li Wireless] New device %s (%s)", info.name.c_str(), MacToString(info.mac).c_str());
                new_device_cb(info);
            }
        }

        if(changed_cb)
        {
            changed_cb();
        }
    }
}

}
