# Implementação de um servidor TCP de espaço de tuplas (LINDA)

**Nome:** Juliano de Castro Lorenzato

## Instruções de compilação e execução

### Servidor Elixir

Para utilizar o servidor Elixir certifique-se de ter Elixir instalado na sua máquina e execute o seguinte comando: `elixir linda.exs`. Desta forma o servidor estará sendo executado na porta `54321` em ambiente local.

### Servidor Go

Para utilizar o servidor Go certifique-se de ter Go instalado na sua máquina e execute o seguinte comando: `go run linda.go`. Desta forma o servidor estará sendo executado na porta `54321` em ambiente local.

### Servidor Rust

Para utilizar o servidor Rust certifique-se de ter o compilador `rustc` instalado na sua máquina e execute o seguinte comando: `rustc linda.rs`, e após `./linda`. Desta forma o servidor estará sendo executado na porta `54321` em ambiente local.

### Servidor C++

Para utilizar o servidor C++ certifique-se de ter o compilador `g++` instalado na sua máquina e execute o seguinte comando: `g++ -std=c++17 linda.cpp -o linda`, e após `./linda`. Desta forma o servidor estará sendo executado na porta `54321` em ambiente local.

## Portas utilizadas

Para todos os servidores foi utilizada a porta `54321` por meio de uma constante.

## Descrição dos Serviços

### WR <*chave_valor*>
  
Insere uma tupla no espaço.

### RD <*chave*>
  
Lê (sem remover) uma tupla com a chave informada.
Operação bloqueante.

### IN <*chave*>
  
Lê e remove uma tupla com a chave informada.
Operação bloqueante.

### EX <*chave_entrada*> <*chave_saida*> <*svc_id*>
  
Remove uma tupla de entrada, aplica um serviço e insere uma nova tupla de saída.

## Exemplos mínimos de interação via TCP

Utilizando `nc` (netcat):

```
nc 127.0.0.1 54321
```

### Exemplo 1 - WR e RD
```
WR teste hello
OK
RD teste
OK hello
```

### Exemplo 2 - IN
```
IN teste
OK hello
```

### Exemplo 3 - EX com servíço válido
```
WR in abcdef
OK
EX in out 1
OK
RD out
OK ABCDEF
```

### Exemplo 4 - EX com serviço inexistente
```
WR in xyz
OK
EX in out 99
NO-SERVICE
```