defmodule Linda do
  use GenServer

  ## ========= START =========

  def start(port \\ 54321) do
    {:ok, _} =
      GenServer.start_link(
        __MODULE__,
        %{space: %{}, wait: []},
        name: __MODULE__
      )

    tcp_listen(port)
  end

  def init(state), do: {:ok, state}

  ## ========= OPERATIONS =========

  def handle_call({:wr, k, v}, _from, state) do
    q = Map.get(state.space, k, :queue.new())
    space = Map.put(state.space, k, :queue.in(v, q))
    {:reply, :ok, %{state | space: space}}
  end

  def handle_call({:rd, k}, from, state) do
    case Map.get(state.space, k) do
      nil ->
        {:noreply, %{state | wait: [{:rd, k, from} | state.wait]}}

      q ->
        {{:value, v}, _} = :queue.out(q)
        {:reply, {:ok, v}, state}
    end
  end

  def handle_call({:in, k}, from, state) do
    case Map.get(state.space, k) do
      nil ->
        {:noreply, %{state | wait: [{:in, k, from} | state.wait]}}

      q ->
        {{:value, v}, q2} = :queue.out(q)

        space =
          if :queue.is_empty(q2),
            do: Map.delete(state.space, k),
            else: Map.put(state.space, k, q2)

        {:reply, {:ok, v}, %{state | space: space}}
    end
  end

  def handle_call({:ex, kin, kout, svc}, from, state) do
    case Map.get(state.space, kin) do
      nil ->
        {:noreply, %{state | wait: [{:ex, kin, kout, svc, from} | state.wait]}}

      q ->
        {{:value, v}, q2} = :queue.out(q)

        space =
          if :queue.is_empty(q2),
            do: Map.delete(state.space, kin),
            else: Map.put(state.space, kin, q2)

        case service(svc, v) do
          {:ok, vout} ->
            qout = Map.get(space, kout, :queue.new())
            space2 = Map.put(space, kout, :queue.in(vout, qout))
            {:reply, :ok, %{state | space: space2}}

          :no_service ->
            {:reply, :no_service, %{state | space: space}}
        end
    end
  end

  ## ========= WAKE BLOCKED =========

  def handle_cast(:wake, state) do
    Enum.each(state.wait, fn req ->
      from = elem(req, tuple_size(req) - 1)
      GenServer.reply(from, :retry)
    end)

    {:noreply, %{state | wait: []}}
  end

  ## ========= SERVICES =========

  defp service(1, v), do: {:ok, String.upcase(v)}
  defp service(2, v), do: {:ok, String.reverse(v)}
  defp service(3, v), do: {:ok, Integer.to_string(String.length(v))}
  defp service(_, _), do: :no_service

  ## ========= TCP =========

  defp tcp_listen(port) do
    {:ok, sock} =
      :gen_tcp.listen(port, [:binary, packet: :line, active: false, reuseaddr: true])

    IO.puts("Linda server listening on port #{port}")
    accept(sock)
  end

  defp accept(sock) do
    {:ok, client} = :gen_tcp.accept(sock)
    spawn(fn -> handle_client(client) end)
    accept(sock)
  end

  defp handle_client(sock) do
    case :gen_tcp.recv(sock, 0) do
      {:ok, line} ->
        resp = process(String.trim(line))
        :gen_tcp.send(sock, resp <> "\n")
        handle_client(sock)

      _ ->
        :gen_tcp.close(sock)
    end
  end

  defp process(cmd) do
    case String.split(cmd) do
      ["WR", k, v] ->
        GenServer.call(__MODULE__, {:wr, k, v})
        GenServer.cast(__MODULE__, :wake)
        "OK"

      ["RD", k] ->
        wait_call({:rd, k}, fn {:ok, v} -> "OK #{v}" end)

      ["IN", k] ->
        wait_call({:in, k}, fn {:ok, v} -> "OK #{v}" end)

      ["EX", kin, kout, svc] ->
        wait_call(
          {:ex, kin, kout, String.to_integer(svc)},
          fn
            :ok -> "OK"
            :no_service -> "NO-SERVICE"
          end
        )

      _ ->
        "ERROR"
    end
  end

  defp wait_call(msg, formatter) do
    case GenServer.call(__MODULE__, msg, :infinity) do
      :retry -> wait_call(msg, formatter)
      resp -> formatter.(resp)
    end
  end
end

# ===== RUN =====
Linda.start(54321)
