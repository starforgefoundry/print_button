import { SvelteSet } from 'svelte/reactivity'
import { deviceApi, type Device, type WifiNetwork } from '$lib/api/device-api'

const POLL_INTERVAL_MS = 2000

export const Action = {
  SAVE_SERVER: 'saveServer',
  SCAN_NETWORKS: 'scanNetworks',
  SAVE_WIFI: 'saveWifi',
} as const
export type Action = (typeof Action)[keyof typeof Action]

export type NoticeKind = 'success' | 'error'

export interface Notice {
  kind: NoticeKind
  text: string
}

export class DeviceManager {
  device = $state<Device | null>(null)
  unreachable = $state(false)
  notice = $state<Notice | null>(null)
  pending = new SvelteSet<Action>()

  serverUrl = $state('')
  token = $state('')

  networks = $state<WifiNetwork[]>([])
  wifiSsid = $state('')
  wifiPassword = $state('')

  canSaveServer = $derived(
    this.serverUrl.length > 0 &&
      (this.token.length > 0 || (this.device?.hasToken === true && this.serverUrl === this.device.serverUrl)),
  )

  start(): () => void {
    this.refresh()
    const timer = setInterval(() => this.refresh(), POLL_INTERVAL_MS)
    return () => clearInterval(timer)
  }

  isPending(action: Action) {
    return this.pending.has(action)
  }

  async refresh() {
    try {
      const device = await deviceApi.getDevice()
      if (!this.device) this.applyDeviceDefaults(device)
      this.device = device
      this.unreachable = false
    } catch {
      this.unreachable = true
    }
  }

  saveServer() {
    return this.run(
      Action.SAVE_SERVER,
      async () => {
        await deviceApi.saveServer({ url: this.serverUrl.trim(), token: this.token.trim() })
        this.token = ''
        await this.refresh()
        if (this.device) this.serverUrl = this.device.serverUrl
      },
      'Saved',
    )
  }

  scanNetworks() {
    return this.run(Action.SCAN_NETWORKS, async () => {
      const networks = await deviceApi.scanNetworks()
      this.networks = uniqueStrongest(networks)
    })
  }

  saveWifi() {
    return this.run(
      Action.SAVE_WIFI,
      () => deviceApi.saveWifi({ ssid: this.wifiSsid, password: this.wifiPassword }),
      `Rebooting to join ${this.wifiSsid}`,
    )
  }

  dismissNotice() {
    this.notice = null
  }

  private applyDeviceDefaults(device: Device) {
    this.serverUrl = device.serverUrl
    this.wifiSsid = device.wifiSsid
  }

  private async run(action: Action, task: () => Promise<unknown>, successText?: string) {
    this.pending.add(action)
    try {
      await task()
      if (successText) this.notice = { kind: 'success', text: successText }
    } catch (error) {
      this.notice = { kind: 'error', text: error instanceof Error ? error.message : String(error) }
    } finally {
      this.pending.delete(action)
    }
  }
}

function uniqueStrongest(networks: WifiNetwork[]): WifiNetwork[] {
  const bySsid = new Map<string, WifiNetwork>()
  for (const network of networks) {
    if (!network.ssid) continue
    const existing = bySsid.get(network.ssid)
    if (!existing || network.rssi > existing.rssi) bySsid.set(network.ssid, network)
  }
  return [...bySsid.values()].sort((a, b) => b.rssi - a.rssi)
}
