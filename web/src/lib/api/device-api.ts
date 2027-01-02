import { z } from 'zod'

export const deviceSchema = z.object({
  hostname: z.string(),
  ip: z.string(),
  mac: z.string(),
  firmwareVersion: z.string(),
  setupPortal: z.boolean(),
  wifiSsid: z.string(),
  wifiConnected: z.boolean(),
  rssi: z.number(),
  serverUrl: z.string(),
  hasToken: z.boolean(),
  lines: z.array(z.string()),
  ledColor: z.number(),
  error: z.string(),
})

export const networkSchema = z.object({
  ssid: z.string(),
  rssi: z.number(),
  secure: z.boolean(),
})

const okSchema = z.object({ ok: z.literal(true) })
const errorSchema = z.object({ error: z.string() })

export type Device = z.infer<typeof deviceSchema>
export type WifiNetwork = z.infer<typeof networkSchema>

export interface ServerSettings {
  url: string
  token: string
}

export interface WifiCredentials {
  ssid: string
  password: string
}

async function request<T>(path: string, schema: z.ZodType<T>, init?: RequestInit): Promise<T> {
  const response = await fetch(path, {
    ...init,
    headers: init?.body ? { 'Content-Type': 'application/json' } : undefined,
  })
  const body: unknown = await response.json().catch(() => ({}))
  if (!response.ok) {
    const parsed = errorSchema.safeParse(body)
    throw new Error(parsed.success ? parsed.data.error : `Request failed (${response.status})`)
  }
  return schema.parse(body)
}

const post = <T>(path: string, schema: z.ZodType<T>, body?: object) =>
  request(path, schema, { method: 'POST', body: JSON.stringify(body ?? {}) })

export const deviceApi = {
  getDevice: () => request('/api/device', deviceSchema),
  saveServer: (settings: ServerSettings) => post('/api/server', okSchema, settings),
  scanNetworks: () => request('/api/wifi/networks', z.array(networkSchema)),
  saveWifi: (credentials: WifiCredentials) => post('/api/wifi', okSchema, credentials),
}
