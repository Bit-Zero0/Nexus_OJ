<script setup lang="ts">
import { RouterLink } from 'vue-router'

import { clusterNodes, problems, submissions } from '../data/mock'
</script>

<template>
  <div class="page">
    <section class="hero-card">
      <div>
        <span class="page-kicker">Nexus OJ Frontend MVP</span>
        <h2 class="hero-title">一套面向中文 OJ 的提交、判题与录题工作台</h2>
        <p class="hero-description">
          设计参考 LeetCode 的清晰密度，但更偏平台控制台：题库、实时判题、Judger 集群和录题后台放在同一套体验里，适合你当前边做后端边拉前端的节奏。
        </p>

        <div class="hero-actions">
          <RouterLink class="action-button" to="/problems">开始刷题</RouterLink>
          <RouterLink class="ghost-button" to="/admin/problems/new">录入新题目</RouterLink>
          <RouterLink class="ghost-button" to="/admin/cluster">查看集群</RouterLink>
        </div>
      </div>

      <div class="hero-side">
        <div class="stat-card">
          <span class="card-label">题库规模</span>
          <strong>{{ problems.length }}</strong>
          <p class="muted">当前展示 Easy / ACM / Functional 三种题目模型。</p>
        </div>
        <div class="stat-card">
          <span class="card-label">实时提交</span>
          <strong>{{ submissions.length }}</strong>
          <p class="muted">判题页预留 WebSocket 连接状态与 testcase 逐步更新区域。</p>
        </div>
        <div class="stat-card">
          <span class="card-label">Judger 节点</span>
          <strong>{{ clusterNodes.length }}</strong>
          <p class="muted">支持 fast / normal / heavy 三条 lane 的分层消费。</p>
        </div>
      </div>
    </section>

    <section class="stat-grid">
      <div class="metric-card">
        <span class="card-label">体验方向</span>
        <strong>中文化</strong>
      </div>
      <div class="metric-card">
        <span class="card-label">视觉风格</span>
        <strong>明亮纸感 + 深夜代码感</strong>
      </div>
      <div class="metric-card">
        <span class="card-label">布局策略</span>
        <strong>工作台优先</strong>
      </div>
      <div class="metric-card">
        <span class="card-label">主题切换</span>
        <strong>日间 / 夜间</strong>
      </div>
    </section>

    <section class="section-grid">
      <div class="span-7 table-shell">
        <div class="page-header">
          <div>
            <span class="eyebrow">重点题目</span>
            <h3 class="section-title">适合先做的前端接入对象</h3>
          </div>
          <RouterLink class="ghost-button" to="/problems">全部题目</RouterLink>
        </div>

        <table>
          <thead>
            <tr>
              <th>题目</th>
              <th>模式</th>
              <th>难度</th>
              <th>通过率</th>
            </tr>
          </thead>
          <tbody>
            <tr v-for="problem in problems" :key="problem.id">
              <td>
                <strong>{{ problem.title }}</strong>
                <span class="muted">{{ problem.tags.join(' / ') }}</span>
              </td>
              <td><span class="tag">{{ problem.mode }}</span></td>
              <td>{{ problem.difficulty }}</td>
              <td>{{ problem.acceptance }}</td>
            </tr>
          </tbody>
        </table>
      </div>

      <div class="span-5 detail-card">
        <div>
          <span class="eyebrow">MVP 范围</span>
          <h3 class="section-title">这一版前端先承接四件事</h3>
        </div>

        <ul class="bullet-list">
          <li>题库浏览与题目详情页，先让用户能看题、筛题、进入提交。</li>
          <li>代码提交页与结果页，为 Gate 的 HTTP + WebSocket 主链路提供最直观的入口。</li>
          <li>录题后台，覆盖题目基础信息、EasyJudger 元数据和测试用例录入。</li>
          <li>集群监控页，直接消费 `/cluster/stats`，给 lane 路由和 Judger 状态做可视化。</li>
        </ul>
      </div>
    </section>
  </div>
</template>
