const API_BASE = import.meta.env.VITE_NEXUS_GATE_URL ?? 'http://127.0.0.1:8848'
const API_TOKEN = import.meta.env.VITE_NEXUS_GATE_TOKEN ?? 'replace-me'

async function request<T>(path: string, init: RequestInit = {}): Promise<T> {
  const response = await fetch(`${API_BASE}${path}`, {
    ...init,
    headers: {
      Authorization: `Bearer ${API_TOKEN}`,
      'Content-Type': 'application/json',
      ...(init.headers ?? {}),
    },
  })

  const data = await response.json()
  if (!response.ok) {
    throw new Error(data.error ?? `request failed: ${response.status}`)
  }
  return data as T
}

export interface ApiProblem {
  problem_id: string
  title: string
  description: string
  statement_md?: string
  input_desc_md?: string
  output_desc_md?: string
  samples_json?: Array<Record<string, unknown>>
  judge_mode: 'acm' | 'easy' | 'functional'
  judge_queue?: '' | 'fast' | 'normal' | 'heavy'
  judge_method?: 'normal' | 'spj'
  judge_config?: Record<string, unknown>
  spj_source_code?: string
  spj_language?: string
  languages: string[]
  tags: string[]
  testcases?: Array<Record<string, unknown>>
  easy_judger?: Record<string, unknown>
  function_details_json?: Record<string, unknown>
  resource_limits?: Record<string, { time_limit_ms: number; memory_limit_kb: number }>
}

export interface ApiSubmission {
  submission_id: string
  problem_id: string
  problem_title: string
  judge_mode: string
  language: string
  source_code: string
  route_lane: string
  route_queue: string
  status: string
  score: number
  max_score: number
  time_used_ms: number | null
  memory_used_kb: number | null
  error_message: string
  judge_summary: Record<string, unknown>
  created_at_ms: number
  updated_at_ms: number
}

export interface ApiClusterNode {
  node_id: string
  status: 'online' | 'busy' | 'unhealthy' | string
  utilization: number
  active_tasks: number
  capacity: number
  ttl_sec?: number
  last_heartbeat_ms?: number
  supported_lanes?: string[] | string
}

export interface ApiClusterStats {
  online_nodes: number
  busy_nodes: number
  unhealthy_nodes: number
  total_nodes: number
  avg_utilization: number
  nodes: ApiClusterNode[]
}

export const api = {
  baseUrl: API_BASE,
  token: API_TOKEN,
  listProblems: async () => request<{ ok: boolean; problems: ApiProblem[] }>('/api/v1/problems'),
  getProblem: async (problemId: string) =>
    request<{ ok: boolean; problem: ApiProblem }>(`/api/v1/problems/${problemId}`),
  createProblem: async (payload: Record<string, unknown>) =>
    request<{ ok: boolean; problem: ApiProblem }>('/api/v1/problems', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
  validateProblem: async (payload: Record<string, unknown>) =>
    request<Record<string, unknown>>('/api/v1/problems/validate', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
  updateProblem: async (problemId: string, payload: Record<string, unknown>) =>
    request<{ ok: boolean; problem: ApiProblem }>(`/api/v1/problems/${problemId}`, {
      method: 'PUT',
      body: JSON.stringify(payload),
    }),
  createSubmission: async (payload: { problem_id: string; language: string; source_code: string }) =>
    request<{
      ok: boolean
      submission_id: string
      queue: string
      route_lane: string
      route_reason: string
      route_degraded: boolean
    }>('/api/v1/judge/submit', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
  createEasySubmission: async (payload: { problem_id: string; answer: unknown }) =>
    request<{
      ok: boolean
      source: string
      submission_id: string
      question_id: string
      result: Record<string, unknown>
    }>('/api/v1/easy-judge/submit', {
      method: 'POST',
      body: JSON.stringify(payload),
    }),
  listSubmissions: async () =>
    request<{ ok: boolean; submissions: ApiSubmission[] }>('/api/v1/submissions'),
  getSubmission: async (submissionId: string) =>
    request<{ ok: boolean; submission: ApiSubmission }>(`/api/v1/submissions/${submissionId}`),
  getClusterStats: async () =>
    request<ApiClusterStats>('/api/v1/cluster/stats'),
  makeSubmissionWsUrl(submissionId: string) {
    const wsBase = API_BASE.replace(/^http/, 'ws')
    return `${wsBase}/ws/v1/submission/${submissionId}?token=${encodeURIComponent(API_TOKEN)}`
  },
}
